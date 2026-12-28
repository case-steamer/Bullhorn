#include "XMLIO.h"
#include "TimeParser.h"

#include <iostream>
#include <iomanip>
#include <sstream>
#include <algorithm>
#include <stdexcept>

namespace
{
    tinyxml2::XMLElement* checkForElement(tinyxml2::XMLNode* n, const char* element)
    {
        tinyxml2::XMLElement* object = n->FirstChildElement(element);
        if (object == nullptr)
            throw std::runtime_error(std::string(element) + " Element not found!");
        return object;
    }

    const char* textGetter(tinyxml2::XMLElement* el)
    {
        auto text = el->GetText();
        if (text == nullptr)
            throw std::runtime_error(std::string(el->Name()) + " text not found!");

        return text;
    }
}

void XMLIO::initBlock()
{
    block = Block{};
}

void XMLIO::initQueue()
{
    queue = Queue{};
}

std::optional<std::vector<mediaAssetSeed>> XMLIO::readMediaManifest(const fs::path& manifestPath)
{
    manifestFailures.clear();
    mediaManifest   manifest;
    std::vector assets =   manifest.allAssets;
    try
    {
        mediaAssetSeed seed;
        tinyxml2::XMLDocument doc;
        if (doc.LoadFile(manifestPath.c_str()) != tinyxml2::XML_SUCCESS)
        {
            auto fault = doc.ErrorStr();
            throw std::runtime_error(fault);
        }
        auto* media_element = checkForElement(&doc, "media");
        auto* MAS_element   = media_element->FirstChildElement("mediaAssetSeed");
        while (MAS_element  != nullptr)
        {
            try
            {
                seed.mediaSource = textGetter(checkForElement(MAS_element, "mediaSource"));
                seed.machineHash = textGetter(checkForElement(MAS_element, "machineHash"));
                seed.strippedFilename = textGetter(checkForElement(MAS_element, "strippedFilename"));
                seed.contentHash = textGetter(checkForElement(MAS_element, "contentHash"));
                seed.filename = textGetter(checkForElement(MAS_element, "filename"));
            }
            catch (const std::exception& e)
            {
                failureCode fc;
                fc.message = e.what();
                fc.failurePath = manifestPath;
                manifestFailures.push_back(fc);
                return std::nullopt;
            }
            assets.push_back(seed);
            MAS_element = MAS_element->NextSiblingElement("mediaAssetSeed");
        }
    }
    catch(const std::exception& e)
    {
        failureCode fc;
        fc.message = e.what();
        fc.failurePath = manifestPath;
        manifestFailures.push_back(fc);
        return std::nullopt;
    }
    return assets;
}

bool XMLIO::readBlock(const fs::path& filepath)
{
    blockFailures.clear();
    bool flag = false;
    try
    {
        Block localBlock;
        tinyxml2::XMLDocument doc;
        if (doc.LoadFile(filepath.c_str()) != tinyxml2::XML_SUCCESS)
        {
            auto fault = doc.ErrorStr();
            throw std::runtime_error(fault);
        }
    
        auto*   block_element   = checkForElement(&doc, "block");
        auto*   time_element    = checkForElement(block_element, "timecode");

        const std::string timecode    = textGetter(time_element);
        TimeParser tp;
        if (!tp.isValid(timecode))
        {
            std::string fault = "Timecode " + timecode + " is not valid!";
            throw std::runtime_error(fault);
        }

        localBlock.hour              = tp.getHour();
        localBlock.minute            = tp.getMinute();
    
        auto* track_element     = block_element->FirstChildElement("track");
        while (track_element    != nullptr)
        {
            Block::Track track;
            track.filepath      = textGetter(checkForElement(track_element, "filepath"));
            track.volume        = std::stof(textGetter(checkForElement(track_element, "volume")));
            track.outputPath    = textGetter(checkForElement(track_element, "output_filepath"));
            localBlock.allTracks.push_back(track);
            track_element = track_element->NextSiblingElement("track");
        }
        block = localBlock;
        flag = true;
    }
    catch (const std::exception& e)
    {
        failureCode fc;
        fc.message = e.what();
        fc.failurePath = filepath;
        blockFailures.push_back(fc);
    }
    return flag;
}

XMLIO::Statii XMLIO::readQueue(const fs::path& filepath)
{
    /*
     * If this function delivers anything except a GOOD evaluation,
     * the caller needs to grab every message from failureCodes,
     * and driver.pushMessage each constructed message.
     */
    auto p_path = filepath.parent_path();
    failureCodes.clear();
    Statii flag = FAILED; //FAILED is the default; must be switched for program to advance.
    Queue localQueue;
    try
    {
        tinyxml2::XMLDocument doc;
        if (doc.LoadFile(filepath.c_str()) != tinyxml2::XML_SUCCESS)
        {
            auto fault = doc.ErrorStr();
            throw std::runtime_error(fault);
        }
    
        auto*   queue_element   = checkForElement(&doc, "queue");
        auto*   block_entry     = queue_element->FirstChildElement("block");
    
    
        while   (block_entry  != nullptr)
        {
            try
            {
                auto*   path_element    = checkForElement(block_entry, "filepath");
                const char* behavior = block_entry->Attribute("behavior");
     
                Queue::BlockEntry entry;
                entry.filepath = p_path/textGetter(path_element);
                if (readBlock(entry.filepath))
                {
                    entry.block         = block;
                    entry.isOverride    = (behavior != nullptr && std::string(behavior) == "override");
                    localQueue.allBlocks.push_back(entry);
                }
                else
                {
                    for (const auto& code : blockFailures)
                    {
                        failureCodes.push_back(code);
                    }
                }
            }
            catch (const std::exception& e)
            {
                failureCode fc;
                fc.message = e.what();
                failureCodes.push_back(fc);
            }
            block_entry = block_entry->NextSiblingElement("block");
        }
        if (failureCodes.empty())
        {
            flag = GOOD;
        }
        else if (!localQueue.allBlocks.empty())
        {
            flag = PARTIAL;
        }
    }
    catch (const std::exception& e)
    {
        failureCode fc;
        fc.message = e.what();
        failureCodes.push_back(fc);
    }
    queue = localQueue;
    return flag;
}

std::unique_ptr<tinyxml2::XMLDocument> XMLIO::buildMediaManifest(
        const std::vector<mediaAssetSeed>& driverDotProjectMediaAssetsValueOf
        ) const
{
    auto    doc             = std::make_unique<tinyxml2::XMLDocument>();
    auto*   media           = doc->NewElement("media");
    for (const mediaAssetSeed& asset : driverDotProjectMediaAssetsValueOf)
    {
        auto* asset_entry = doc->NewElement("mediaAssetSeed");

        //The next three lines will not compile in Windows.
        //Fix this when we port to Windows.
        auto* mediaSource = doc->NewElement("mediaSource");
        mediaSource->SetText(asset.mediaSource.c_str());
        asset_entry->InsertEndChild(mediaSource);

        auto* mHash = doc->NewElement("machineHash");
        mHash->SetText(asset.machineHash.c_str());
        asset_entry->InsertEndChild(mHash);

        auto* strippedFilename = doc->NewElement("strippedFilename");
        strippedFilename->SetText(asset.strippedFilename.c_str());
        asset_entry->InsertEndChild(strippedFilename);

        auto* contentHash = doc->NewElement("contentHash");
        contentHash->SetText(asset.contentHash.c_str());
        asset_entry->InsertEndChild(contentHash);

        auto* filename = doc->NewElement("filename");
        filename->SetText(asset.filename.c_str());
        asset_entry->InsertEndChild(filename);

        media->InsertEndChild(asset_entry);
    }

    doc->InsertEndChild(media);
    return doc;
}

std::unique_ptr<tinyxml2::XMLDocument> XMLIO::buildBlock()
{
    auto    doc = std::make_unique<tinyxml2::XMLDocument>();
    auto*   block_element   = doc->NewElement("block");
    auto*   time_element    = doc->NewElement("timecode");

    std::ostringstream oss;
    oss << std::setw(2) << std::setfill('0') << block.hour << ":"
        << std::setw(2) << std::setfill('0') << block.minute;
    auto timecode = oss.str();
    time_element->SetText(timecode.c_str());
    block_element->InsertEndChild(time_element);

    for (const Block::Track& track : block.allTracks)
    {
        auto* track_element =   doc->NewElement("track");
        auto* filepath_element =doc->NewElement("filepath");
        auto* volume_element =  doc->NewElement("volume");
        auto* output_element =  doc->NewElement("output_filepath");
        
        auto track_label    = track.filepath.c_str();
        auto volume_label   = std::to_string(track.volume);
        auto output_label   = track.outputPath.c_str();

        filepath_element->SetText(track_label);
        volume_element->SetText(volume_label.c_str());
        output_element->SetText(output_label);

        track_element->InsertEndChild(filepath_element);
        track_element->InsertEndChild(volume_element);
        track_element->InsertEndChild(output_element);
        block_element->InsertEndChild(track_element);
    }
    doc->InsertEndChild(block_element);
    return doc;
}

std::unique_ptr<tinyxml2::XMLDocument> XMLIO::buildQueue(const fs::path& filepath)
{
    auto    doc             = std::make_unique<tinyxml2::XMLDocument>();
    auto*   queue_element   = doc->NewElement("queue");
    for (const Queue::BlockEntry& block : queue.allBlocks)
    {
        auto* block_entry = doc->NewElement("block");
        auto* filepath_element=doc->NewElement("filepath");

        auto r_path = block.filepath.lexically_relative(filepath);
        filepath_element->SetText(r_path.c_str());
        block_entry->SetAttribute("behavior", block.isOverride ? "override" : "wait");

        block_entry->InsertEndChild(filepath_element);
        queue_element->InsertEndChild(block_entry);
    }
    doc->InsertEndChild(queue_element);
    return doc;
}

void XMLIO::setTime(int hour, int minute)
{
    block.hour = hour;
    block.minute = minute;
}

void XMLIO::addData(const fs::path& filepath)
{
    Block::Track track;
    track.filepath = filepath;
    block.allTracks.push_back(track);
}

void XMLIO::addBlock(const Queue::BlockEntry& entry)
{
    queue.allBlocks.push_back(entry);
}

void XMLIO::subtractBlock(const fs::path& filepath)
{
    const auto it = std::find_if(queue.allBlocks.begin(), queue.allBlocks.end(), [&](const Queue::BlockEntry& i){return i.filepath == filepath;});
    if (it != queue.allBlocks.end())
        queue.allBlocks.erase(it);
}

void XMLIO::writeMediaManifest(
        const fs::path& filepath, 
        const std::vector<mediaAssetSeed>& driverDotProjectMediaAssetsValueOf
        ) const
{
    auto doc_to_write = buildMediaManifest(driverDotProjectMediaAssetsValueOf);
    doc_to_write->SaveFile(filepath.c_str());
}

void XMLIO::writeBlock(const fs::path& filepath) 
{
    auto doc_to_write = buildBlock();
    doc_to_write->SaveFile(filepath.c_str());
}

void XMLIO::writeQueue(const fs::path& filepath)
{
    auto doc_to_write = buildQueue(filepath.parent_path());
    doc_to_write->SaveFile(filepath.c_str());
}

Block& XMLIO::getBlock()
{
    return block;
}

Queue& XMLIO::getQueue()
{
    return queue;
}

Queue& XMLIO::getQueue(const fs::path& filepath)
{
    readQueue(filepath);
    return queue;
}

