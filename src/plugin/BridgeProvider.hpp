#pragma once
#include "Provider.hpp"
#include <filesystem>
#include <string_view>
namespace retrorack::plugin {
std::filesystem::path resourceDirectory();
std::unique_ptr<Backend> loadBridgeBackend(const std::filesystem::path& resources,std::string_view expectedSHA,std::string_view expectedResetSHA={},std::string_view expectedArchiveSHA={});
}
