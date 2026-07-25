#include "PairingActivity.h"

#include <ArduinoJson.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <WiFi.h>

#include "ArticleServerStore.h"
#include "MappedInputManager.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "network/HttpDownloader.h"
#include "util/QrUtils.h"

namespace {
constexpr const char* kBackendBase = "https://xteink-articles-production.up.railway.app";
constexpr unsigned long kCodeTtlMs = 10UL * 60UL * 1000UL;  // must match the server's pairing_codes TTL
constexpr unsigned long kPairedDismissMs = 1500;
constexpr int kMaxConsecutiveFailures = 3;

std::string macDeviceId() {
  String mac = WiFi.macAddress();
  mac.replace(":", "");
  return std::string(mac.c_str());
}

std::string randomHexCode() {
  char buf[9];
  snprintf(buf, sizeof(buf), "%08x", static_cast<unsigned int>(esp_random()));
  return std::string(buf);
}
}  // namespace

void PairingActivity::onEnter() {
  Activity::onEnter();
  deviceId = macDeviceId();
  pairingCode = randomHexCode();
  state = State::REGISTERING;
  statusMessage = tr(STR_SYNC_REGISTERING);
  requestUpdate();

  if (registerCode()) {
    qrPayload = std::string(kBackendBase) + "/pair?code=" + pairingCode;
    state = State::POLLING;
    pollingStartedMs = millis();
    consecutiveFailures = 0;
  } else {
    state = State::ERROR;
    errorMessage = tr(STR_SYNC_SERVER_UNREACHABLE);
  }
  requestUpdate();
}

void PairingActivity::onExit() { Activity::onExit(); }

bool PairingActivity::registerCode() {
  std::string url = std::string(kBackendBase) + "/pair/register?code=" + pairingCode + "&device=" + deviceId;
  std::string body;
  return HttpDownloader::fetchUrl(url, body);
}

void PairingActivity::pollOnce() {
  std::string url = std::string(kBackendBase) + "/pair/status?code=" + pairingCode + "&wait=25";
  std::string body;

  if (!HttpDownloader::fetchUrl(url, body)) {
    consecutiveFailures++;
    if (consecutiveFailures >= kMaxConsecutiveFailures) {
      state = State::ERROR;
      errorMessage = tr(STR_SYNC_SERVER_UNREACHABLE);
      requestUpdate();
    }
    return;
  }
  consecutiveFailures = 0;

  JsonDocument doc;
  if (deserializeJson(doc, body) != DeserializationError::Ok) {
    return;  // malformed response; try again next loop() (bounded by the TTL check below)
  }

  if (doc["claimed"] | false) {
    const char* username = doc["username"] | "";
    const char* password = doc["password"] | "";
    const char* feedUrl = doc["feed_url"] | "";
    if (username[0] == '\0' || password[0] == '\0') {
      // Claimed but the reveal window already closed before we got here.
      state = State::EXPIRED;
      errorMessage = tr(STR_SYNC_CODE_EXPIRED);
      requestUpdate();
      return;
    }
    ARTICLE_STORE.setCredential(username, password, feedUrl);
    LOG_INF("PAIR", "Paired as %s", username);
    state = State::PAIRED;
    pairedAtMs = millis();
    requestUpdate();
  }
  // else: not claimed yet, loop() will call pollOnce() again
}

void PairingActivity::loop() {
  if (state == State::POLLING) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      ActivityResult cancelled;
      cancelled.isCancelled = true;
      setResult(std::move(cancelled));
      finish();
      return;
    }
    if (millis() - pollingStartedMs > kCodeTtlMs) {
      state = State::EXPIRED;
      errorMessage = tr(STR_SYNC_CODE_EXPIRED);
      requestUpdate();
      return;
    }
    pollOnce();
    return;
  }

  if (state == State::PAIRED) {
    if (millis() - pairedAtMs > kPairedDismissMs) {
      // Default-constructed ActivityResult has isCancelled=false: success.
      finish();
    }
    return;
  }

  if (state == State::EXPIRED || state == State::ERROR) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      onEnter();  // regenerate a fresh code and retry from scratch
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      ActivityResult cancelled;
      cancelled.isCancelled = true;
      setResult(std::move(cancelled));
      finish();
    }
  }
}

void PairingActivity::render(RenderLock&&) {
  renderer.clearScreen();
  auto metrics = UITheme::getInstance().getMetrics();
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();

  if (state == State::REGISTERING) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2, statusMessage.c_str());
    renderer.displayBuffer();
    return;
  }

  if (state == State::POLLING) {
    GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, tr(STR_SYNC_PAIR_DEVICE),
                  nullptr);

    const int availableWidth = pageWidth - 40;
    const int availableHeight =
        pageHeight - metrics.topPadding - metrics.headerHeight - metrics.verticalSpacing * 3 - 60;
    const int startY = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;

    const Rect qrBounds(20, startY, availableWidth, availableHeight);
    QrUtils::drawQrCode(renderer, qrBounds, qrPayload);

    renderer.drawCenteredText(UI_10_FONT_ID, startY + availableHeight + metrics.verticalSpacing,
                              tr(STR_SYNC_SCAN_TO_PAIR));

    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer();
    return;
  }

  if (state == State::PAIRED) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2, tr(STR_SYNC_PAIRED));
    renderer.displayBuffer();
    return;
  }

  // EXPIRED / ERROR
  renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 20, errorMessage.c_str());
  renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 + 10, tr(STR_TAP_TO_RETRY));
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_RETRY), "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
