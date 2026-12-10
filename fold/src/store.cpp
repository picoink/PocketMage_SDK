#include "fold_store.h"
#include <algorithm>
#include <cerrno>
#include <cctype>
#include <fcntl.h>
#include <mutex>
#include <cstdio>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
namespace fold {
// FatFs replacement has two renames. Directory recovery must see one side of
// that transaction, and two writers must never share the same staging file.
static std::mutex writers;
static std::mutex directoryTransactions;
static bool suffix(const std::string &s, const char *tail) {
  auto n = std::char_traits<char>::length(tail);
  return s.size() >= n && std::equal(s.end() - n, s.end(), tail,
                                     [](unsigned char a, char b) { return std::tolower(a) == b; });
}
static bool reserved(const std::string &s) {
  return suffix(s, ".fold-new") || suffix(s, ".fold-old");
}
std::string Store::resolve(const std::string &path) const {
  if (path.empty() || path.front() != '/' || path.find_first_of("\\:") != path.npos ||
      path.find('\0') != path.npos)
    return {};
  if (path == "/")
    return root_;
  std::string result = root_;
  for (size_t i = 1; i <= path.size();) {
    auto next = path.find('/', i);
    auto part = path.substr(i, next - i);
    if (part.empty() || part == "." || part == ".." || reserved(part))
      return {};
    result += "/" + part;
#ifndef ESP_PLATFORM
    struct stat info;
    if (lstat(result.c_str(), &info) == 0 && S_ISLNK(info.st_mode))
      return {};
#endif
    if (next == path.npos)
      break;
    i = next + 1;
  }
  return result;
}
bool Store::mkdir(const std::string &path) const {
  auto full = resolve(path);
  if (full.empty())
    return false;
  struct stat info;
  return ::mkdir(full.c_str(), 0755) == 0 ||
         (errno == EEXIST && stat(full.c_str(), &info) == 0 && S_ISDIR(info.st_mode));
}
static bool recover(const std::string &full) {
  auto backup = full + ".fold-old";
  struct stat info;
#ifdef ESP_PLATFORM
  int status = stat(backup.c_str(), &info);
#else
  int status = lstat(backup.c_str(), &info);
#endif
  if (status != 0)
    return errno == ENOENT;
  if (!S_ISREG(info.st_mode))
    return false;
  if (stat(full.c_str(), &info) == 0)
    return unlink(backup.c_str()) == 0;
  return errno == ENOENT && rename(backup.c_str(), full.c_str()) == 0;
}
bool Store::read(const std::string &path, std::string &out, size_t limit) const {
  std::lock_guard<std::mutex> lock(directoryTransactions);
  auto full = resolve(path);
  if (full.empty() || !recover(full))
    return false;
  struct stat info;
  if (stat(full.c_str(), &info) || !S_ISREG(info.st_mode) || size_t(info.st_size) > limit)
    return false;
  FILE *f = fopen(full.c_str(), "rb");
  if (!f)
    return false;
  std::string data(info.st_size, '\0');
  bool ok = fread(data.data(), 1, data.size(), f) == data.size();
  fclose(f);
  if (ok)
    out.swap(data);
  return ok;
}
bool Store::write(const std::string &path, const std::string &value) const {
  auto full = resolve(path);
  std::lock_guard<std::mutex> writer(writers);
  {
    std::lock_guard<std::mutex> lock(directoryTransactions);
    if (full.empty() || path == "/" || !recover(full))
      return false;
  }
  auto temp = full + ".fold-new";
  unlink(temp.c_str());
  int fd = open(temp.c_str(), O_CREAT | O_EXCL | O_WRONLY, 0600);
  if (fd < 0)
    return false;
  FILE *f = fdopen(fd, "wb");
  if (!f) {
    close(fd);
    unlink(temp.c_str());
    return false;
  }
  bool ok = fwrite(value.data(), 1, value.size(), f) == value.size() && fflush(f) == 0 &&
            fsync(fileno(f)) == 0;
  if (fclose(f) != 0 || !ok) {
    unlink(temp.c_str());
    return false;
  }
  std::lock_guard<std::mutex> lock(directoryTransactions);
  if (rename(temp.c_str(), full.c_str()) == 0)
    return true;
  // FatFs cannot replace an existing file. Keep a recoverable predecessor.
  struct stat info;
  auto backup = full + ".fold-old";
  if (stat(full.c_str(), &info) || !S_ISREG(info.st_mode) || rename(full.c_str(), backup.c_str()))
    return false;
  ok = rename(temp.c_str(), full.c_str()) == 0;
  return recover(full) && ok;
}
bool Store::list(const std::string &path, std::vector<Entry> &out) const {
  std::lock_guard<std::mutex> lock(directoryTransactions);
  auto full = resolve(path);
  DIR *d = full.empty() ? nullptr : opendir(full.c_str());
  if (!d)
    return false;
  out.clear();
  std::vector<std::string> names;
  while (auto *e = readdir(d)) {
    std::string name = e->d_name;
    if (suffix(name, ".fold-old"))
      name.resize(name.size() - 9);
    if (name != "." && name != ".." && !reserved(name))
      names.push_back(name);
  }
  closedir(d);
  std::sort(names.begin(), names.end());
  names.erase(std::unique(names.begin(), names.end()), names.end());
  for (const auto &name : names) {
    auto file = resolve((path == "/" ? "" : path) + "/" + name);
    struct stat info;
    if (!file.empty() && recover(file) && stat(file.c_str(), &info) == 0)
      out.push_back({name, S_ISDIR(info.st_mode)});
  }
  return true;
}
bool Store::remove(const std::string &path) const {
  std::lock_guard<std::mutex> lock(directoryTransactions);
  auto full = resolve(path);
  return !full.empty() && path != "/" && recover(full) && unlink(full.c_str()) == 0;
}
} // namespace fold
