#include "links.h"

#include <algorithm>
#include <cctype>

namespace {
std::string trimmed(const std::string& text) {
  const auto first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) return "";
  return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

bool has_prefix(const std::string& text, const std::string& prefix) { return text.compare(0, prefix.size(), prefix) == 0; }

// The web app's host, with or without www., in any case
bool is_web_host(std::string host) {
  std::transform(host.begin(), host.end(), host.begin(), [](unsigned char c) { return std::tolower(c); });
  if (const auto port = host.find(':'); port != std::string::npos) host.erase(port);
  return host == "jugglemaster.net" || host == "www.jugglemaster.net";
}

// The query of a link to the web app without its scheme (jugglemaster.net/?pattern=531); none for another site
std::optional<std::string> web_query(const std::string& rest) {
  const auto end = rest.find_first_of("/?");
  if (!is_web_host(rest.substr(0, end))) return std::nullopt;
  const auto query = rest.find('?');
  return query == std::string::npos ? "" : rest.substr(query + 1);
}
}  // namespace

std::optional<std::string> link_query(const std::string& text) {
  std::string link = trimmed(text);
  if (link.empty() || link.find_first_of(" \t\r\n") != std::string::npos) return std::nullopt;
  if (const auto fragment = link.find('#'); fragment != std::string::npos) link.erase(fragment);
  if (has_prefix(link, "jugglemaster:")) {
    const auto query = link.find('?');
    return query == std::string::npos ? "" : link.substr(query + 1);
  }
  for (const char* scheme : {"https://", "http://"}) {
    if (has_prefix(link, scheme)) return web_query(link.substr(std::string(scheme).size()));
  }
  if (link.find("://") != std::string::npos) return std::nullopt;
  // the query alone, with or without its "?"
  if (link[0] == '?') return link.substr(1);
  if (link.find('/') == std::string::npos && link.find('=') != std::string::npos && link.find('?') == std::string::npos) {
    return link;
  }
  return web_query(link);
}
