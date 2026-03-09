#include <iostream>
#include <string>

namespace {

struct RecordingOptions {
  int fps;
  std::string container;
  bool include_cursor;
};

int Fail(const std::string& message) {
  std::cerr << message << std::endl;
  return 1;
}

}  // namespace

int main() {
  const RecordingOptions options{15, "mp4", true};

  if (options.fps <= 0) {
    return Fail("fps must be positive");
  }

  if (options.container != "mp4" && options.container != "mkv") {
    return Fail("unsupported recording container");
  }

  if (!options.include_cursor) {
    return Fail("default recording should include cursor in MVP");
  }

  return 0;
}
