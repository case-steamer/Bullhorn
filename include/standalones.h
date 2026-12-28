#pragma once

#include <string>
#include <fstream>
#include <filesystem>
#include <optional>

#include "sha256.h"

namespace fs = std::filesystem;

namespace hashes
{
    std::optional<std::string> getFileHash(const fs::path& file);
    std::string getMachineHash();
}

namespace os
{
    std::optional<std::string> getMachineId();
}

