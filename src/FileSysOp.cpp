#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <cctype>

#include "Driver.h"
#include "FileSysOp.h"
#include "standalones.h"

FileSysOp::FileSysOp(Driver& driver) : driver(driver)
{
}


bool    FileSysOp::isValid(const fs::path& input) const
{
    return fs::exists(input);
}

bool    FileSysOp::isValid(const fs::path& input, const std::vector<std::string>& extensions) const
{
    if (!fs::exists(input)) return false;
    for (const std::string& suffix : extensions)
    {
        if (input.extension() == suffix) return true;
    }
    return false;
}

bool    FileSysOp::isValid(const fs::path& input, const Queue& queue) const
{
    if (!fs::exists(input)) return false;
    for (Queue::BlockEntry ent : queue.allBlocks)
    {
        if (input == ent.filepath) return true;
    }
    return false;
}

bool    FileSysOp::isValidBlockName(const fs::path& input, char identifier) const
{
    bool valid = true;
    std::string name = input.stem().string();
    if (name.size() != 5)
        return false;
    if (name[0] != identifier)
        return false;

    name.erase(0, 1);
    for (int i = 0; i < 4; i++)
    {
        if (!std::isdigit(static_cast<unsigned char>(name[i])))
        {
            valid = false;
        }
    }
    return valid;
}

std::optional<int>     FileSysOp::nextBlockID(const Queue& queue, char identifier) const
{
    std::vector<int> blockStems;
    std::optional<int> newID;
    //The following auto& be will be a Queue::BlockEntry
    for (const auto& be : queue.allBlocks)
    {
        if (isValidBlockName(be.filepath, identifier))
        {
            std::string beStem = be.filepath.stem().string().erase(0, 1);
            int stemNum = std::stoi(beStem);
            blockStems.push_back(stemNum);
        }
    } 
    for (int i = 0; i < 1440; i++)
    {
        if (std::find(blockStems.begin(), blockStems.end(), i) == blockStems.end())
        {
            newID = i;
            break;
        }
    }
    return newID;
}

std::optional<std::string>    FileSysOp::bringInFile(const fs::path& input) const
{
    /*This function's name obfuscates its real purpose, which is copy file.
    This name was chosen deliberately however, to avoid a visual naming conflict
    with std::filesystem::copy_file.*/
    auto fileHash = hashes::getFileHash(input);
    if (!fileHash.has_value())
    {
        driver.pushMessage("Hashing failed! Could not copy file.");
        return std::nullopt;
    }
    std::string workingHash = fileHash.value();
    std::optional<std::string> prefix;
    auto hashCollection = driver.serveContentHashes();
    if (hashCollection.empty())
        prefix.emplace(workingHash.substr(0, minPrefixLength));
    else
        prefix = determineAssetPrefix(workingHash);
    fs::path origin = driver.activeProject.value().homeDir;
    try
    {
        if (prefix.has_value())
        {
            std::string dest = std::string(
                    origin/"media"/prefix.value()
                    ) + input.extension().string();
            bool result = fs::copy_file(input, dest);
            if (result)
            {
                driver.pushMessage("Copy successful!");
                return dest;
            }
            else
            {
                driver.pushMessage("Copy failed for error: runtime copy error");
                return std::nullopt;
            }
        }
        else
        {
            driver.pushMessage("Copy failed for error: prefix has no value");
            return std::nullopt;
        }
    }
    catch (const std::runtime_error& e)
    {
        driver.pushMessage(e.what());
        return std::nullopt;
    }
}

void    FileSysOp::deleteFile(const fs::path& input)
{
    if (fs::exists(input))
        fs::remove(input);
}

std::optional<Project>    FileSysOp::createNewProject(const fs::path& root) const
{
    Project candidate(root);
    try
    {
        if (fs::create_directory(candidate.homeDir))
        {
            fs::create_directory(candidate.media);
            fs::create_directory(candidate.blocks);
            auto mMStream = std::ofstream(candidate.mediaManifest);
            auto fStream = std::ofstream(candidate.queue);

            if (fStream.is_open() && mMStream.is_open())
            {
                fStream.close();
                mMStream.close();
            }
            else
            {
                driver.pushMessage("Generation Failed.");
                driver.pushMessage("Deleting Artifacts");
     
                fs::remove_all(candidate.homeDir);
     
                driver.pushMessage("Done!");
                return std::nullopt;
            }
        }
        else
        {
            driver.pushMessage("Generation Failed.");
            driver.pushMessage("Deleting Artifacts");
    
            fs::remove_all(candidate.homeDir);
    
            driver.pushMessage("Done!");
            return std::nullopt;
        }
    }
    catch (const std::exception& e)
    {
        driver.pushMessage("Project Generation Failed with exception:\n" + std::string(e.what()));
        driver.pushMessage("Deleting Artifacts");

        fs::remove_all(candidate.homeDir);

        driver.pushMessage("Done!");
        return std::nullopt;
    }
    return candidate;
}

std::optional<Project> FileSysOp::loadProject(const fs::path& root) const
{
    bool members[4] = {false, false, false, false};

    Project base = Project(root);

    if (fs::exists(base.blocks))
        members[0] = true;
    if (fs::exists(base.media))
        members[1] = true;
    if (fs::exists(base.mediaManifest))
        members[2] = true;
    if (fs::exists(base.queue))
        members[3] = true;

    for (bool m : members)
    {
        if (!m)
            return std::nullopt;
    }

    return base;
}

fs::path FileSysOp::getMediaPath() const
{
    return mediaPath;
}

std::optional<std::string> FileSysOp::determineAssetPrefix(const std::string& contentHash) const
{
    int     baseline    = minPrefixLength;
    bool    isUnique    = false;
    std::optional<std::string> rValue;
    try
    {
        std::vector<std::string> hashes = driver.serveContentHashes();

        while (!isUnique)
        {
            std::string prefix = contentHash.substr(0, baseline);
            if (hashes.empty())
                return prefix;
            for (std::string h : hashes)
            {
                std::string workingStr = h.substr(0, baseline );
                if (prefix == workingStr && prefix != contentHash)
                {
                    baseline++;
                    break;
                }
                if (h == hashes.back() && prefix != workingStr)
                {
                    rValue.emplace(prefix);
                    isUnique = true;
                }
                if (prefix == workingStr && prefix == contentHash)
                {
                    throw std::runtime_error(
                            "function FileSysOp::determineAssetPrefix was called in error!"
                            );
                    break;
                }
            }
        }
        if (rValue.has_value())
            return rValue;
    }
    catch (const std::exception& e)
    {
        driver.pushMessage(e.what());
    }
    return std::nullopt;
}
