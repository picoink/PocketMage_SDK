#pragma once
#include <string>
#include <vector>
namespace fold {
struct Entry {
  std::string name;
  bool directory;
};
class Store {
public:
  explicit Store(std::string root) : root_(std::move(root)) {
  }
  // Virtual paths are absolute within this volume. Reject dot components,
  // reserved transaction suffixes and symlinks at every level.
  std::string resolve(const std::string &path) const;
  bool mkdir(const std::string &path) const;
  bool read(const std::string &path, std::string &out, size_t limit = 1024 * 1024) const;
  bool write(const std::string &path, const std::string &value) const;
  bool list(const std::string &path, std::vector<Entry> &out) const;
  bool remove(const std::string &path) const;

private:
  std::string root_;
};
} // namespace fold
