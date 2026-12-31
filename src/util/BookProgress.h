#pragma once

#include <algorithm>
#include <string>

struct BookProgress {
  int percent = -1;
  int page = 0;
  int total = 0;
  bool unread = false;

  static BookProgress atPageEnd(float fraction, int index, int count, bool finished = false) {
    if (finished) return {100};
    if (index < 0 || count <= index || !(fraction >= 0 && fraction <= 1)) return {};
    return {std::min(99, static_cast<int>(fraction * 100 + 0.5f)), index + 1, count};
  }
};

BookProgress savedBookProgress(const std::string& path, bool unopened = false);
int loadBookProgress(const std::string& path);
