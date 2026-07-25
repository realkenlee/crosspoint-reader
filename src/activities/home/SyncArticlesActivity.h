#pragma once
#include <OpdsParser.h>

#include <string>
#include <vector>

#include "activities/Activity.h"

/**
 * Home-menu entry point for the Xteink Articles pipeline: pairs the device
 * (via PairingActivity) if not already paired, then fetches the article
 * queue and downloads anything not already on the SD card into /Articles.
 *
 * Deliberately does NOT cache the paired credential in a member captured at
 * construction time (unlike OpdsBookBrowserActivity's `OpdsServer server`,
 * which is safe there because pairing can't happen mid-browse). Here pairing
 * can complete *during* this activity's lifetime, so every credential read
 * goes through ARTICLE_STORE fresh, at the point of use.
 */
class SyncArticlesActivity final : public Activity {
 public:
  explicit SyncArticlesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("SyncArticles", renderer, mappedInput) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class State { CHECK_WIFI, WIFI_SELECTION, PAIRING, LOADING, DOWNLOADING, SUMMARY, ERROR };

  State state = State::CHECK_WIFI;
  std::string statusMessage;
  std::string errorMessage;
  std::string currentTitle;
  int downloadedCount = 0;
  int skippedCount = 0;
  size_t downloadProgress = 0;
  size_t downloadTotal = 0;

  void checkAndConnectWifi();
  void launchWifiSelection();
  void onWifiSelectionComplete(bool connected);
  void launchPairing();
  void onPairingComplete(bool cancelled);
  void fetchAndDownload();
  bool preventAutoSleep() override { return true; }
};
