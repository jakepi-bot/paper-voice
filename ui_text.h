#pragma once

#include <string>

// Word-wrap one piece of text onto three ~19-column lines for the 200 px panel
// at the 18 px body font. 19 columns is what fits: "It's 7:56 AM on Friday,"
// measures 201 px at 18 px, which overflows, so a break comes earlier. Only
// ASCII spaces are break points, and a hard break is taken only when no space
// was found, so UTF-8 sequences stay intact.
inline void ui_wrap(const std::string &in, std::string &l1, std::string &l2, std::string &l3) {
  const size_t cols = 19;
  l1.clear();
  l2.clear();
  l3.clear();
  if (in.empty())
    return;

  std::string rest = in;
  std::string *lines[3] = {&l1, &l2, &l3};
  for (int i = 0; i < 3; i++) {
    while (!rest.empty() && rest.front() == ' ')
      rest.erase(rest.begin());
    if (rest.empty())
      return;
    if (rest.size() <= cols || i == 2) {
      if (rest.size() > cols)
        *lines[i] = rest.substr(0, cols) + " ...";
      else
        *lines[i] = rest;
      return;
    }
    size_t split = rest.rfind(' ', cols);
    if (split == std::string::npos || split == 0)
      split = cols;
    *lines[i] = rest.substr(0, split);
    rest = rest.substr(split);
  }
}
