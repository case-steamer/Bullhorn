#pragma once

#include <string>
#include <fstream>
#include <filesystem>
#include <optional>

#include "sha256.h"

namespace fs = std::filesystem;

namespace hashes
{
    inline std::optional<std::string> getFileHash(const fs::path& file)
    {
        std::ifstream binaryOpen(file, std::ios::binary);
        if (!binaryOpen.is_open())
            return std::nullopt;
             
        SHA256 pHash;
        constexpr int bufferSize = 64 * 1024;
        char binBuffer[bufferSize];
        while (binaryOpen)
        {
            binaryOpen.read(binBuffer, sizeof binBuffer);
            pHash.add(binBuffer, binaryOpen.gcount());
        }
    
        if (binaryOpen.bad())
            return std::nullopt;
    
    
        std::string rHash = pHash.getHash();
    
        return rHash;
    }
}

