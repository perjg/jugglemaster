// Links to the juggler: a web app link (https://jugglemaster.net/?pattern=531&...), a jugglemaster: link, or
// the query string alone.
#pragma once

#include <optional>
#include <string>

// The query string of a link, without the "?" ("" for a link without one); none for text that is not a link
std::optional<std::string> link_query(const std::string& text);
