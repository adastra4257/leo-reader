#pragma once
// In-memory stand-in for the SD card, with switches to make operations fail.
#include <fcntl.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

struct FakeCard {
  std::map<std::string, std::string> files;
  std::set<std::string> dirs;
  bool mounted = true;
  // Path that refuses to open for writing / gets cut short / cannot be renamed onto.
  std::string failOpenForWrite;
  std::string shortWrite;
  std::string failRenameTo;
  std::string failRemove;
  int writes = 0;
};
FakeCard& card();

class HalFile {
 public:
  HalFile() = default;
  HalFile(std::string path, bool writable, bool valid) : path_(std::move(path)), writable_(writable), valid_(valid) {}
  size_t fileSize() { return valid_ ? card().files[path_].size() : 0; }
  // A folder: the files directly inside it, handed out by openNextFile.
  static HalFile folder(const std::string& path);
  bool isDirectory() const { return directory_; }
  HalFile openNextFile() {
    if (next_ >= children_.size()) return HalFile();
    return HalFile(children_[next_++], false, true);
  }
  void getName(char* out, size_t size) const {
    const size_t slash = path_.rfind('/');
    snprintf(out, size, "%s", path_.c_str() + (slash == std::string::npos ? 0 : slash + 1));
  }
  int read(void* buf, size_t count);
  size_t write(const void* buf, size_t count);
  void flush() {}
  bool close() {
    const bool was = valid_;
    valid_ = false;
    return was;
  }
  operator bool() const { return valid_; }

 private:
  std::string path_;
  bool writable_ = false;
  bool valid_ = false;
  bool directory_ = false;
  std::vector<std::string> children_;
  size_t next_ = 0;
};

class HalStorage {
 public:
  bool ready() const { return card().mounted; }
  bool exists(const char* path) {
    return card().mounted && (card().files.count(path) > 0 || card().dirs.count(path) > 0);
  }
  bool remove(const char* path);
  bool rename(const char* from, const char* to);
  bool ensureDirectoryExists(const char* path) {
    card().dirs.insert(path);
    return true;
  }
  bool openFileForRead(const char* module, const char* path, HalFile& file);
  bool openFileForWrite(const char* module, const char* path, HalFile& file);
  HalFile open(const char* path, int flags = O_RDONLY);
  bool readFileToString(const char* module, const std::string& path, size_t cap, std::string& out);
  static HalStorage& getInstance();
};
#define Storage HalStorage::getInstance()
