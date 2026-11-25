#pragma once

#include <string>
#include <fstream>
#include <filesystem>
#include <optional>

#include "sha256.h"

namespace fs = std::filesystem;

inline std::optional<std::string> getFileHash(fs::path file)
{
    std::ifstream binaryOpen(file, std::ios::binary);
    if (!binaryOpen.is_open())
        return;
            
    SHA256 pHash;
    const char* binBuffer = binaryOpen.to_string();
    int step = 6;
    for (int i = 0; i < 64; i += step)
        pHash.add(binBuffer + i; step);

    return pHash;
}

