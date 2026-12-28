#pragma once

#include <filesystem>
#include <vector>
#include <memory>
#include <optional>
#include <string>

#include "tinyxml2.h"

#include "SpecialStructs.h"
#include "Block.h"
#include "Queue.h"

namespace fs = std::filesystem;

class XMLIO
{
    private:
        fs::path    filepath;
        fs::path    outputPath;
        Block       block;
        Queue       queue;
    public:
        enum Statii {GOOD, PARTIAL, FAILED};
        struct failureCode {std::string message; std::optional<fs::path> failurePath;};
        std::vector<failureCode> manifestFailures;
        std::vector<failureCode> blockFailures;
        std::vector<failureCode> failureCodes;
        void        initBlock();
        void        initQueue();
        std::optional<std::vector<mediaAssetSeed>> readMediaManifest(const fs::path& manifestPath);
        bool        readBlock(const fs::path& filepath);
        Statii      readQueue(const fs::path& filepath);
        std::unique_ptr<tinyxml2::XMLDocument> buildMediaManifest(
                const std::vector<mediaAssetSeed>& driverDotProjectMediaAssetsValueOf
                ) const;
        std::unique_ptr<tinyxml2::XMLDocument> buildBlock();
        std::unique_ptr<tinyxml2::XMLDocument> buildQueue(const fs::path& filepath);
        void        setTime(int hour, int minute);
        void        addData(const fs::path& filepath);
        void        addBlock(const Queue::BlockEntry& entry);
        void        subtractBlock(const fs::path& filepath);
        //void        addData(const float volume);
        //^Will bring this function back in eventually^
        void        writeMediaManifest(
                const fs::path& filepath,
                const std::vector<mediaAssetSeed>& driverDotProjectMediaAssetsValueOf
                ) const;
        void        writeBlock(const fs::path& filepath);
        void        writeQueue(const fs::path& filepath);
        Block& getBlock();
        Queue& getQueue();
        Queue& getQueue(const fs::path& filepath);
};

