#pragma once
#include "undertow/network.hpp"

namespace undertow::net {
int runServer(const World&, NetworkOptions, bool exitWhenEmpty, bool (*stopping)(),
              const std::filesystem::path& recording = {});
}
