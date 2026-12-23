#pragma once

#include <filesystem>
#include <string>
#include <vector>
#include <optional>

#include "Project.h"
#include "Queue.h"
class   Driver;

namespace fs = std::filesystem;

class FileSysOp
{
    public:
        FileSysOp(Driver& driver);
        bool isValid(const fs::path& input) const;
        bool isValid(const fs::path& input, const std::vector<std::string>& extensions) const;
        bool isValid(const fs::path& input, const Queue& queue) const;
        bool isValidBlockName(const fs::path& input, char identifier) const;
        std::optional<int>  nextBlockID(const Queue& queue, char identifier) const;
        std::optional<std::string> bringInFile(const fs::path& input, const std::string hashValue) const;
        void deleteFile(const fs::path& input);
        std::optional<Project> createNewProject(const fs::path& root) const;
        std::optional<Project> loadProject(const fs::path& root) const;
        fs::path getMediaPath() const;

    private:
        Driver& driver;
        static constexpr int minPrefixLength = 6;
        fs::path mediaPath;
        std::optional<std::string> determineAssetPrefix(const std::string& contentHash) const;
};
