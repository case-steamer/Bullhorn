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
        void bringInFile(const fs::path& input) const;
        void deleteFile(const fs::path& input);
        std::optional<Project> createNewProject(const fs::path& root) const;
        std::optional<Project> loadProject(const fs::path& root) const;
        fs::path getMediaPath() const;

    private:
        /*It should be here noted that the baseline value for a file import prefix
         * shall be 6; in the cpp file you will see the number 6 used several times,
         * for just this purpose. To the uninitiated, this will look like I am using
         * magic numbers; I am not, however. Due to the fact that iteration will
         * happen while testing for an appropriate moderation of the file hash,
         * it was deemed appropriate that the number 6 should not be stored here as
         * a global variable.
         */
        Driver& driver;
        fs::path mediaPath;
        std::optional<std::string> determineAssetPrefix(const std::string& contentHash) const;
};
