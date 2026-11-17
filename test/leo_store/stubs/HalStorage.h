#pragma once
// In-memory stand-in for the SD card, with switches to make operations fail.
#include <fcntl.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>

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
  bool isDirectory() const { return false; }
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
};

class HalStorage {
 public:
  bool ready() const { return card().mounted; }
  bool exists(const char* path) { return card().mounted && card().files.count(path) > 0; }
  bool remove(const char* path);
  bool rename(const char* from, const char* to);
  bool ensureDirectoryExists(const char* path) {
    card().dirs.insert(path);
    return true;
  }
  bool openFileForRead(const char* module, const char* path, HalFile& file);
  bool openFileForWrite(const char* module, const char* path, HalFile& file);
  HalFile open(const char* path, int flags);
  bool readFileToString(const char* module, const std::string& path, size_t cap, std::string& out);
  static HalStorage& getInstance();
};
#define Storage HalStorage::getInstance()
