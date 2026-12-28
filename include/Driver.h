#pragma once

#include <queue>
#include <deque>
#include <filesystem>
#include <string>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <functional>
#include <optional>
#include <atomic>

#include "standalones.h"
#include "TimeParser.h"
#include "FileSysOp.h"
#include "AudioPlayer.h"
#include "XMLIO.h"
#include "SpecialStructs.h"
#include "Project.h"

namespace fs = std::filesystem;
using WorkQueue = std::queue<Queue::BlockEntry>;

class Driver
{
    public:
        Driver(XMLIO& xmlio);
        XMLIO&      xmlio;
        FileSysOp   systemAgent;
        AudioPlayer audioPlayer;
        TimeParser  parser;
        const std::string machineHash = hashes::getMachineHash();
        void        publicTrigger();
        std::thread startPerform();
        void        refreshQueue();
        fs::path    activeBlockFile;
        std::optional<Project>                      activeProject;
        std::optional<std::vector<mediaAssetSeed>>  projectMediaAssets;
        void        addToActiveBlock(const fs::path& trackPath);
        void        removeTrackFromBlock(int index);
        void        removeBlockFromQueue();
        void        resetProject(const Project& p);
        enum        Mode {EDIT = 0, PERFORM};
        std::function<void()>   onTrigger = [this](){executor = startPerform();};
        std::atomic<bool>    qFinished = true;
        Mode        getMode() const;
        std::deque<msgData> messageDeck;
        std::vector<std::string> serveContentHashes() const;
        void        pushMessage(const std::string& message);
        void        destroy();
        ~Driver();

    private:
        std::string             filepath;
        Mode                    current_mode = Mode::EDIT;
        std::mutex              guard;
        std::condition_variable performance_listener;
        std::atomic<bool>       performance_state = false;
        std::thread             executor;
        std::thread             stopper;
        void stop();
        WorkQueue               qBucket;
        std::mutex              excluder;
        /*The mutex and atomic below are to be used by a block worker (as defined in
        Driver.cpp) to control which thread has authority to be broadcasting
        at any given time.*/
        std::mutex                  broadcast_protector;
        std::atomic<bool>           preempt = false;
};
