#pragma once
#include <I18n.h>

#include <string>

#include "activities/Activity.h"

/**
 * Displays a QR code the Xteink Articles iPhone app scans to claim this
 * device, then long-polls the backend until claimed. On success, saves the
 * issued credential into ArticleServerStore and finishes with a success
 * result. The caller (SyncArticlesActivity) must re-read ARTICLE_STORE fresh
 * after this returns rather than relying on any value captured before pairing.
 */
class PairingActivity final : public Activity {
 public:
  explicit PairingActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("Pairing", renderer, mappedInput) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class State { REGISTERING, POLLING, PAIRED, EXPIRED, ERROR };

  State state = State::REGISTERING;
  std::string deviceId;
  std::string pairingCode;
  std::string qrPayload;
  std::string statusMessage;
  std::string errorMessage;
  unsigned long pollingStartedMs = 0;
  unsigned long pairedAtMs = 0;
  int consecutiveFailures = 0;

  bool registerCode();
  void pollOnce();
  bool preventAutoSleep() override { return true; }
};
