#include "HalStorage.h"

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <fstream>
#include <sstream>

class HalFile::Impl {
 public:
  FILE* fp = nullptr;
  bool isDir = false;
  std::string dirPath;
  DIR* dir = nullptr;
  ~Impl() {
    if (fp) fclose(fp);
    if (dir) closedir(dir);
  }
};

HalFile::HalFile() : impl(nullptr) {}
HalFile::HalFile(std::unique_ptr<Impl> i) : impl(std::move(i)) {}
HalFile::~HalFile() = default;
HalFile::HalFile(HalFile&&) = default;
HalFile& HalFile::operator=(HalFile&&) = default;

void HalFile::flush() {
  if (impl && impl->fp) fflush(impl->fp);
}
size_t HalFile::getName(char* name, size_t len) {
  if (!impl) return 0;
  const std::string base = impl->dirPath.substr(impl->dirPath.find_last_of('/') + 1);
  const size_t n = std::min(len - 1, base.size());
  memcpy(name, base.c_str(), n);
  name[n] = '\0';
  return n;
}
size_t HalFile::size() { return fileSize(); }
size_t HalFile::fileSize() {
  if (!impl || !impl->fp) return 0;
  const long pos = ftell(impl->fp);
  fseek(impl->fp, 0, SEEK_END);
  const long sz = ftell(impl->fp);
  fseek(impl->fp, pos, SEEK_SET);
  return sz < 0 ? 0 : static_cast<size_t>(sz);
}
uint64_t HalFile::fileSize64() { return fileSize(); }
bool HalFile::seek(size_t pos) { return seekSet(pos); }
bool HalFile::seek64(uint64_t pos) { return seekSet(static_cast<size_t>(pos)); }
bool HalFile::seekCur(int64_t offset) { return impl && impl->fp && fseek(impl->fp, offset, SEEK_CUR) == 0; }
bool HalFile::seekSet(size_t offset) {
  return impl && impl->fp && fseek(impl->fp, static_cast<long>(offset), SEEK_SET) == 0;
}
int HalFile::available() const {
  if (!impl || !impl->fp) return 0;
  const long pos = ftell(impl->fp);
  fseek(impl->fp, 0, SEEK_END);
  const long end = ftell(impl->fp);
  fseek(impl->fp, pos, SEEK_SET);
  return static_cast<int>(end - pos);
}
size_t HalFile::position() const { return impl && impl->fp ? static_cast<size_t>(ftell(impl->fp)) : 0; }
int HalFile::read(void* buf, size_t count) {
  if (!impl || !impl->fp) return -1;
  return static_cast<int>(fread(buf, 1, count, impl->fp));
}
int HalFile::read() {
  if (!impl || !impl->fp) return -1;
  const int c = fgetc(impl->fp);
  return c;
}
size_t HalFile::write(const void* buf, size_t count) {
  return impl && impl->fp ? fwrite(buf, 1, count, impl->fp) : 0;
}
size_t HalFile::write(uint8_t b) { return write(&b, 1); }
bool HalFile::rename(const char* newPath) {
  if (!impl) return false;
  return ::rename(impl->dirPath.c_str(), newPath) == 0;
}
bool HalFile::isDirectory() const { return impl && impl->isDir; }
void HalFile::rewindDirectory() {
  if (impl && impl->dir) rewinddir(impl->dir);
}
bool HalFile::close() {
  if (!impl) return false;
  if (impl->fp) {
    fclose(impl->fp);
    impl->fp = nullptr;
  }
  if (impl->dir) {
    closedir(impl->dir);
    impl->dir = nullptr;
  }
  return true;
}
HalFile HalFile::openNextFile() { return HalFile(); }
bool HalFile::isOpen() const { return impl && (impl->fp != nullptr || impl->dir != nullptr); }
HalFile::operator bool() const { return isOpen(); }

std::vector<String> HalStorage::listFiles(const char* path, int maxFiles) {
  std::vector<String> out;
  DIR* d = opendir(path);
  if (!d) return out;
  struct dirent* entry;
  while ((entry = readdir(d)) != nullptr && static_cast<int>(out.size()) < maxFiles) {
    if (std::string(entry->d_name) == "." || std::string(entry->d_name) == "..") continue;
    out.emplace_back(entry->d_name);
  }
  closedir(d);
  return out;
}

String HalStorage::readFile(const char* path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return String();
  std::ostringstream ss;
  ss << f.rdbuf();
  return String(ss.str());
}

bool HalStorage::readFileToStream(const char* path, Print& out, size_t chunkSize) {
  FILE* fp = fopen(path, "rb");
  if (!fp) return false;
  std::vector<char> buf(chunkSize);
  size_t n;
  while ((n = fread(buf.data(), 1, chunkSize, fp)) > 0) {
    out.write(reinterpret_cast<const uint8_t*>(buf.data()), n);
  }
  fclose(fp);
  return true;
}

size_t HalStorage::readFileToBuffer(const char* path, char* buffer, size_t bufferSize, size_t maxBytes) {
  FILE* fp = fopen(path, "rb");
  if (!fp) return 0;
  const size_t toRead = maxBytes > 0 ? std::min(maxBytes, bufferSize - 1) : bufferSize - 1;
  const size_t n = fread(buffer, 1, toRead, fp);
  buffer[n] = '\0';
  fclose(fp);
  return n;
}

bool HalStorage::writeFile(const char* path, const String& content) {
  FILE* fp = fopen(path, "wb");
  if (!fp) return false;
  fwrite(content.c_str(), 1, content.length(), fp);
  fclose(fp);
  return true;
}

bool HalStorage::ensureDirectoryExists(const char* path) { return mkdir(path); }

HalFile HalStorage::open(const char* path, oflag_t oflag) {
  auto impl = std::make_unique<HalFile::Impl>();
  struct stat st;
  if (stat(path, &st) == 0 && (st.st_mode & S_IFDIR)) {
    impl->isDir = true;
    impl->dirPath = path;
    impl->dir = opendir(path);
  } else {
    const bool write = (oflag & O_WRONLY) || (oflag & O_RDWR);
    impl->fp = fopen(path, write ? "wb+" : "rb");
    impl->dirPath = path;
  }
  return HalFile(std::move(impl));
}

bool HalStorage::mkdir(const char* path, bool) {
  return ::mkdir(path, 0755) == 0 || errno == EEXIST;
}
bool HalStorage::exists(const char* path) {
  struct stat st;
  return stat(path, &st) == 0;
}
bool HalStorage::remove(const char* path) { return ::remove(path) == 0; }
bool HalStorage::rename(const char* oldPath, const char* newPath) { return ::rename(oldPath, newPath) == 0; }
bool HalStorage::rmdir(const char* path) { return ::rmdir(path) == 0; }

bool HalStorage::openFileForRead(const char*, const char* path, HalFile& file) {
  file = open(path, O_RDONLY);
  return file.isOpen();
}
bool HalStorage::openFileForRead(const char* m, const std::string& path, HalFile& file) {
  return openFileForRead(m, path.c_str(), file);
}
bool HalStorage::openFileForRead(const char* m, const String& path, HalFile& file) {
  return openFileForRead(m, path.c_str(), file);
}
bool HalStorage::openFileForWrite(const char*, const char* path, HalFile& file) {
  file = open(path, O_WRONLY);
  return file.isOpen();
}
bool HalStorage::openFileForWrite(const char* m, const std::string& path, HalFile& file) {
  return openFileForWrite(m, path.c_str(), file);
}
bool HalStorage::openFileForWrite(const char* m, const String& path, HalFile& file) {
  return openFileForWrite(m, path.c_str(), file);
}
bool HalStorage::removeDir(const char* path) { return rmdir(path); }
