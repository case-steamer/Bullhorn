#pragma once

#include <chrono>
#include <vector>
#include <string>
#include <filesystem>

struct msgData
{
    std::string message;
    std::chrono::steady_clock::time_point timestamp;
};

struct mediaManifest
{
    struct Asset
    {
        //path/to/file/.type
        std::filesystem::path   mediaSource;
        //an sha256 hash identifying the machine on whom the sourcepath is true
        std::string             machineHash;
        //name of the stem stripped of filepath and filetype
        std::string             strippedFilename;
        //an sha256 identifying the bytes identifying the content in the file
        std::string             contentHash;
        //the filename that this track will be saved under in the media folder
        //these filenames will be the first 6 or more characters
        //(until uniqueness is achieved) of each content hash
        std::string             filename;
    };
    std::vector<Asset> allAssets;
};

