#include "ArticleServerStore.h"

#include <Logging.h>
#include <ObfuscationUtils.h>

void ArticleServerStore::toJson(JsonDocument& doc) const {
  doc["paired"] = paired;
  doc["username"] = username;
  doc["password_obf"] = obfuscation::obfuscateToBase64(password);
  doc["feed_url"] = feedUrl;
}

bool ArticleServerStore::fromJson(JsonVariantConst doc) {
  paired = doc["paired"] | false;
  username = doc["username"] | "";
  feedUrl = doc["feed_url"] | "";
  bool needsResave = false;
  password = extractPassword(doc, needsResave);

  LOG_DBG("ARTS", "Loaded article server credential, paired=%d", paired);

  if (needsResave) {
    requestResave();
  }

  return true;
}

bool ArticleServerStore::setCredential(const std::string& newUsername, const std::string& newPassword,
                                       const std::string& newFeedUrl) {
  paired = true;
  username = newUsername;
  password = newPassword;
  feedUrl = newFeedUrl;
  LOG_DBG("ARTS", "Saved article server credential for %s", username.c_str());
  return saveToFile();
}

bool ArticleServerStore::clearCredential() {
  paired = false;
  username.clear();
  password.clear();
  feedUrl.clear();
  return saveToFile();
}
