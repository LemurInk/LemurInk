#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace fake {
inline bool primaryProgressMissing = false;
inline std::vector<std::string> progressFetches, sent;
// Returns the response body; an empty body is sent as HTTP 500.
inline std::function<std::string(const std::string& method, const std::string& url, const std::string& body)> server;
}  // namespace fake
namespace freeink {
class SecureHttpClient {
 public:
  void end() {}
  int GET() {
    const bool primary = url_.find("filename-id") != std::string::npos;
    fake::progressFetches.push_back(primary ? "filename-id" : "binary-id");
    return primary && fake::primaryProgressMissing ? 404 : 200;
  }
  std::string getString() const {
    return url_.find("filename-id") != std::string::npos ? R"({"progress":"/primary"})"
                                                         : R"({"progress":"/alternate"})";
  }
  int sendRequest(const char*, const std::string& body) {
    fake::sent.push_back(body);
    return 200;
  }
  void setInsecure() {}
  bool begin(const std::string& url) {
    url_ = url;
    return true;
  }
  void addHeader(const std::string&, const std::string&) {}
  template <typename Sink>
  int sendRequest(const char* method, const uint8_t* data, size_t length, Sink sink) {
    const std::string response = fake::server(method, url_, std::string(reinterpret_cast<const char*>(data), length));
    if (response.empty()) return 500;
    sink(reinterpret_cast<const uint8_t*>(response.data()), response.size());
    return 200;
  }
  bool responseComplete() const { return true; }

 private:
  std::string url_;
};
}  // namespace freeink
