#include "SyncArticlesActivity.h"

#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <OpdsStream.h>
#include <WiFi.h>

#include "ArticleServerStore.h"
#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "activities/network/PairingActivity.h"
#include "activities/network/WifiSelectionActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "network/HttpDownloader.h"
#include "util/BookCacheUtils.h"
#include "util/OpdsFilename.h"
#include "util/UrlUtils.h"

namespace {
constexpr const char* kArticlesFolder = "/Articles";
}

void SyncArticlesActivity::onEnter() {
  Activity::onEnter();
  state = State::CHECK_WIFI;
  statusMessage = tr(STR_CHECKING_WIFI);
  downloadedCount = 0;
  skippedCount = 0;
  errorMessage.clear();
  requestUpdate();

  checkAndConnectWifi();
}

void SyncArticlesActivity::onExit() {
  Activity::onExit();
  if (WiFi.getMode() != WIFI_MODE_NULL) {
    WiFi.disconnect(false);
    delay(30);
    silentRestart();
  }
}

void SyncArticlesActivity::loop() {
  if (state == State::WIFI_SELECTION || state == State::PAIRING) return;

  if (state == State::CHECK_WIFI || state == State::LOADING || state == State::DOWNLOADING) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) onGoHome();
    return;
  }

  if (state == State::ERROR) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      state = State::CHECK_WIFI;
      statusMessage = tr(STR_CHECKING_WIFI);
      requestUpdate();
      checkAndConnectWifi();
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      onGoHome();
    }
    return;
  }

  if (state == State::SUMMARY) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm) ||
        mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      onGoHome();
    }
  }
}

void SyncArticlesActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();

  if (state == State::CHECK_WIFI || state == State::LOADING) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2, statusMessage.c_str());
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer();
    return;
  }

  if (state == State::DOWNLOADING) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 40, tr(STR_DOWNLOADING));
    auto title = renderer.truncatedText(UI_10_FONT_ID, currentTitle.c_str(), pageWidth - 40);
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 10, title.c_str());
    if (downloadTotal > 0) {
      GUI.drawProgressBar(renderer, Rect{50, pageHeight / 2 + 20, pageWidth - 100, 20}, downloadProgress,
                          downloadTotal);
    }
    renderer.displayBuffer();
    return;
  }

  if (state == State::ERROR) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 20, tr(STR_ERROR_MSG));
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 + 10, errorMessage.c_str());
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_RETRY), "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer();
    return;
  }

  // SUMMARY
  char summary[96];
  snprintf(summary, sizeof(summary), tr(STR_SYNC_SUMMARY), downloadedCount, skippedCount);
  renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2, summary);
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SYNC_DONE), "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}

void SyncArticlesActivity::checkAndConnectWifi() {
  if (WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0)) {
    if (!ARTICLE_STORE.isPaired()) {
      launchPairing();
    } else {
      state = State::LOADING;
      statusMessage = tr(STR_LOADING);
      requestUpdate();
      fetchAndDownload();
    }
    return;
  }
  launchWifiSelection();
}

void SyncArticlesActivity::launchWifiSelection() {
  state = State::WIFI_SELECTION;
  requestUpdate();

  startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) { onWifiSelectionComplete(!result.isCancelled); });
}

void SyncArticlesActivity::onWifiSelectionComplete(const bool connected) {
  if (!connected) {
    state = State::ERROR;
    errorMessage = tr(STR_WIFI_CONN_FAILED);
    requestUpdate();
    return;
  }
  if (!ARTICLE_STORE.isPaired()) {
    launchPairing();
  } else {
    state = State::LOADING;
    statusMessage = tr(STR_LOADING);
    requestUpdate(true);
    fetchAndDownload();
  }
}

void SyncArticlesActivity::launchPairing() {
  state = State::PAIRING;
  requestUpdate();

  startActivityForResult(std::make_unique<PairingActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) { onPairingComplete(result.isCancelled); });
}

void SyncArticlesActivity::onPairingComplete(bool cancelled) {
  if (cancelled) {
    onGoHome();
    return;
  }
  // ARTICLE_STORE was just updated by PairingActivity — read it fresh below,
  // never from a value captured before pairing happened.
  state = State::LOADING;
  statusMessage = tr(STR_LOADING);
  requestUpdate(true);
  fetchAndDownload();
}

void SyncArticlesActivity::fetchAndDownload() {
  // Deliberately re-read the singleton here rather than caching these at
  // construction or in launchPairing(): pairing can complete mid-lifecycle,
  // and a stale/empty copy is exactly the bug this activity must not have.
  const std::string username = ARTICLE_STORE.getUsername();
  const std::string password = ARTICLE_STORE.getPassword();
  const std::string feedUrl = ARTICLE_STORE.getFeedUrl();

  if (feedUrl.empty()) {
    state = State::ERROR;
    errorMessage = tr(STR_SYNC_NOT_PAIRED);
    requestUpdate();
    return;
  }

  OpdsParser parser;
  {
    OpdsParserStream stream{parser};
    if (!HttpDownloader::fetchUrl(feedUrl, stream, username, password)) {
      state = State::ERROR;
      errorMessage = tr(STR_SYNC_SERVER_UNREACHABLE);
      requestUpdate();
      return;
    }
  }

  if (!parser) {
    state = State::ERROR;
    errorMessage = tr(STR_SYNC_SERVER_UNREACHABLE);
    requestUpdate();
    return;
  }

  if (!Storage.exists(kArticlesFolder) && !Storage.mkdir(kArticlesFolder)) {
    LOG_ERR("SYNC", "mkdir failed for %s", kArticlesFolder);
    state = State::ERROR;
    errorMessage = tr(STR_SYNC_SERVER_UNREACHABLE);
    requestUpdate();
    return;
  }

  const auto entries = std::move(parser).getEntries();
  downloadedCount = 0;
  skippedCount = 0;

  for (const auto& entry : entries) {
    if (entry.type != OpdsEntryType::BOOK) continue;

    std::string filename = std::string(kArticlesFolder) + "/" +
                           opdsBookFilename(entry.author, entry.title, OpdsFilenameFormat::TitleOnly);

    if (Storage.exists(filename.c_str())) {
      skippedCount++;
      continue;
    }

    state = State::DOWNLOADING;
    currentTitle = entry.title;
    downloadProgress = downloadTotal = 0;
    requestUpdate(true);

    // href may be relative to the feed URL, same convention OPDS browsing uses.
    const std::string downloadUrl = UrlUtils::buildUrl(feedUrl, entry.href);

    const auto result = HttpDownloader::downloadToFile(
        downloadUrl, filename,
        [this](const size_t downloaded, const size_t total) {
          downloadProgress = downloaded;
          downloadTotal = total;
          requestUpdate(true);
        },
        nullptr, username, password);

    if (result == HttpDownloader::OK) {
      clearBookCache(filename);
      downloadedCount++;
    } else {
      LOG_ERR("SYNC", "Download failed for %s: %d", entry.title.c_str(), static_cast<int>(result));
    }
  }

  state = State::SUMMARY;
  requestUpdate();
}
