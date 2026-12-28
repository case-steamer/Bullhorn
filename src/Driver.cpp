#include "TimeParser.h"
#include "Driver.h"

#include <cassert>
#include <thread>
#include <chrono>
#include <iostream>
#include <string>
#include <algorithm>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <sstream>
#include <iomanip>


Driver::Driver(XMLIO& xmlio) : xmlio(xmlio), systemAgent(*this)
{
}

void Driver::refreshQueue()
{
    while(!activeBlockFile.empty())
    {
        if (!activeProject)
        {
            pushMessage("no queue file loaded!");
            audioPlayer.playBeep();
            return;
        }

        if (systemAgent.isValid(activeBlockFile, xmlio.getQueue()))
        {
            xmlio.initBlock();
            activeBlockFile.clear();
            return;
        }

        Queue::BlockEntry entry;
        entry.filepath      = activeBlockFile;
        entry.block         = xmlio.getBlock();
        entry.isOverride    = false;

        xmlio.addBlock(entry);
        xmlio.writeQueue(activeProject->queue);

        xmlio.initBlock();
        activeBlockFile.clear();
    }
}

std::thread Driver::startPerform()
{
    qFinished = false;
    refreshQueue();
    audioPlayer.engage();
    while (!qBucket.empty())
        qBucket.pop();
    const Queue& queue = xmlio.getQueue();
    std::vector<Queue::BlockEntry> sortedBlocks = queue.allBlocks;
    std::sort(sortedBlocks.begin(), sortedBlocks.end(),
            [](const Queue::BlockEntry& a, const Queue::BlockEntry& b)
            {
            return (a.block.hour * 60 + a.block.minute) < (b.block.hour * 60 + b.block.minute);
            });
    for (const Queue::BlockEntry& entry : sortedBlocks)
    {
        qBucket.push(entry);
    }

    
    auto blockWorker = [&]()
    {
        preempt = true;
        while (true)
        {
            Queue::BlockEntry next;
            {
                std::lock_guard<std::mutex> qLock(excluder);
                if (qBucket.empty())
                {
                    break;
                }
                next = qBucket.front();
                qBucket.pop();
            }

            TimeParser localParser;
            
            std::ostringstream oss;
            oss << std::setw(2) << std::setfill('0') << next.block.hour << 
            ":" << 
            std::setw(2) << std::setfill('0') << next.block.minute;
            std::string scheduledTime = oss.str();
            if (!localParser.isValid(scheduledTime))
                continue;
            if (!localParser.isValidTime())
            {
             continue;
            }
            std::unique_lock<std::mutex> stopLock(guard);
            auto state = performance_listener.wait_for(stopLock, std::chrono::seconds((int)localParser.secondsUntil()), [this]{return !performance_state;});
            if (state)
            {
                break;
            }
            stopLock.unlock();
            if (next.isOverride)
            {
                preempt = true;
                audioPlayer.interrupt();
            }
            {
                std::lock_guard<std::mutex> broadcast_guard(broadcast_protector);
                audioPlayer.engage();
                preempt = false;
                for (const Block::Track& track : next.block.allTracks)
                {
                    if (!performance_state || preempt)
                    {
                        break;
                    }
                    audioPlayer.playTrack(activeProject->homeDir/track.outputPath, track.volume);
                }
            }
        }
    };

    auto func = [blockWorker, this]()
    {
        std::thread worker1(blockWorker);
        std::thread worker2(blockWorker);
        worker1.join();
        worker2.join();
        if (this->performance_state)
        {
           this->qFinished = true;
        }
    };

    performance_state = true;
    onTrigger = [this](){stop();};
    current_mode = PERFORM;
    std::thread returnThread(func);
    return      returnThread;
}

void Driver::addToActiveBlock(const fs::path& inputPath)
{
    Block::Track track;
    track.filepath = inputPath;
    if (activeBlockFile.empty() || !activeProject.has_value())
    {
        pushMessage("There is no block selected.");
        return;
    }

    fs::path w_path;
    try
    {
        w_path     = fs::canonical(inputPath); //fs::path
    }
    catch (const std::exception& ex)
    {
        pushMessage("Canonical path for " + std::string(inputPath) + " threw exception:");
        pushMessage(ex.what());
        return;
    }

    auto v_hashes   = serveContentHashes(); //std::vector
    auto result     = hashes::getFileHash(inputPath); //std::optional<string>
    if (!result.has_value())
    {
        pushMessage("Hashing failed! Could not copy file.");
        return;
    }

    auto w_hash = result.value(); //std::string
    std::optional<int> pos;
    for (const std::string& h : v_hashes)
    {
        if (h == w_hash)
        {
            pos.emplace(&h - v_hashes.data());
            break;
        }
    }

    if (!pos.has_value())
    {   auto file           = systemAgent.bringInFile(w_path, w_hash);
        if (file.has_value())
        {
            track.outputPath = file.value(); 
            
            mediaAssetSeed seed;
            seed.mediaSource = w_path;
            seed.machineHash = this->machineHash;
            seed.strippedFilename = track.filepath.stem();
            seed.contentHash = w_hash;
            seed.filename = track.outputPath;
     
            projectMediaAssets.value().push_back(seed);
            xmlio.writeMediaManifest(activeProject.value().mediaManifest, projectMediaAssets.value());
        }
        else
            return;
    }
    else
    {
        std::string e_path  = std::string(projectMediaAssets.value()[pos.value()].filename);
        std::string out     = "media/";

        if (e_path.substr(0, 6) == out)
        {
            track.outputPath = projectMediaAssets.value()[pos.value()].filename;
        }
        else
        {
            track.outputPath = out + projectMediaAssets.value()[pos.value()].filename;
        }
    }

    xmlio.getBlock().allTracks.push_back(track);
    xmlio.writeBlock(activeBlockFile);

}

void Driver::removeTrackFromBlock(int index)
{
    Block& block = xmlio.getBlock();
    if (index < 0 || index >= (int)block.allTracks.size())
        return;
    block.allTracks.erase(block.allTracks.begin() + index);
    xmlio.writeBlock(activeBlockFile);
}

void Driver::removeBlockFromQueue()
{
    xmlio.subtractBlock(activeBlockFile);
}

void Driver::resetProject(const Project& p)
{
    if (current_mode == PERFORM)
    {
        destroy();
        audioPlayer.engage();
    }
    activeProject.emplace(p);
    projectMediaAssets.emplace();
    activeBlockFile.clear();
}

Driver::Mode Driver::getMode() const
{
    return current_mode;
}

void Driver::stop()
{
    //need to implement threading so that the gui render() isn't dependent on 
    //the return from executor.join().
    auto func = [this]()
    {
        std::unique_lock<std::mutex> gate(guard);
        performance_state = false;
        gate.unlock();
        audioPlayer.interrupt();
        performance_listener.notify_all();
        executor.join();
    };
    if (stopper.joinable())
    {
        stopper.join();
    }
    stopper = std::thread(func);
    onTrigger = [this](){executor = startPerform();};
    current_mode = EDIT;
}

void Driver::publicTrigger()
{
    if (activeProject || current_mode == PERFORM)
    {
        onTrigger();
    }
    else
    {
        pushMessage("No queue file loaded!");
    }
}

std::vector<std::string> Driver::serveContentHashes() const
{
    assert(projectMediaAssets.has_value());
    std::vector<std::string> contentHashes;
    for (const mediaAssetSeed& m : projectMediaAssets.value())
    {
        contentHashes.push_back(m.contentHash);
    }
    return contentHashes;
}

void Driver::pushMessage(const std::string& message)
{
    msgData data;

    data.message    = message;
    data.timestamp  = std::chrono::steady_clock::now();

    messageDeck.push_back(data);
}

void Driver::destroy()
{
    audioPlayer.interrupt();
    try {
        if (current_mode == PERFORM)
        {
            stop();
        }
        if (stopper.joinable())
        {
            stopper.join();
        }
        if (executor.joinable())
        {
            executor.join();
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what();
    }
}

Driver::~Driver()
{
    destroy();
}

