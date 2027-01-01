#pragma once
#include <CrossPointPosition.h>
#include <Epub.h>

#include <memory>
struct SavedProgressPosition {
  std::string xpath;
  float percentage;
};
namespace ProgressMapper {
inline SavedProgressPosition toSavedProgress(const std::shared_ptr<Epub>&, CrossPointPosition) {
  return {"/here", 0.5f};
}
}  // namespace ProgressMapper
