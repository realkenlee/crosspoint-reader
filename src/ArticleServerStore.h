#pragma once
#include <ArduinoJson.h>
#include <PersistableStore.h>

#include <string>

/**
 * Singleton class for storing the single paired Xteink Articles credential on
 * the SD card. Mirrors OpdsServerStore's obfuscation scheme (XOR with the
 * device's hardware MAC, base64-encoded) but holds one entry, not a list —
 * each X3 pairs with exactly one backend account.
 */
class ArticleServerStore : public PersistableStore<ArticleServerStore> {
 private:
  bool paired = false;
  std::string username;
  std::string password;  // Plaintext in memory; obfuscated with hardware key on disk
  std::string feedUrl;

  ArticleServerStore() = default;

  friend class PersistableStore<ArticleServerStore>;

 public:
  static const char* getFilePath() { return "/.crosspoint/articles.json"; }
  void toJson(JsonDocument& doc) const;
  bool fromJson(JsonVariantConst doc);

  bool isPaired() const { return paired; }
  const std::string& getUsername() const { return username; }
  const std::string& getPassword() const { return password; }
  const std::string& getFeedUrl() const { return feedUrl; }

  // Persists the credential immediately (writes to SD) so any other Activity
  // reading this singleton afterward — in this boot session or a future one
  // — sees it. Callers must never cache these fields in a member copied at
  // construction time; always read the singleton fresh at the point of use.
  bool setCredential(const std::string& newUsername, const std::string& newPassword, const std::string& newFeedUrl);
  bool clearCredential();
};

#define ARTICLE_STORE ArticleServerStore::getInstance()
