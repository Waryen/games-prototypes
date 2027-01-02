#include "engine/engine.hpp"

namespace eng {

char ParsedLevel::at(int c, int r) const {
  if (r < 0 || c < 0 || r >= rows || c >= cols) return '#';
  return rowsText[r][c];
}

ParsedLevel parseLevelMap(const std::vector<std::string>& rows) {
  ParsedLevel p;
  p.rowsText = rows;
  p.rows = (int)rows.size();
  p.cols = rows.empty() ? 0 : (int)rows[0].size();
  return p;
}

}  // namespace eng
