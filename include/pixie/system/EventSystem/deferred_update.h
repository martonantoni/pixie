#pragma once

class cDeferredUpdate;

class cDeferredUpdateManager final
{
    struct cQueue
    {
        std::vector<cDeferredUpdate*> mRequestors;
        uint64_t mFirstRequestID = 1;
    };
    std::array<cQueue, 2> mQueues;
    cQueue* mWriteQueue = &mQueues[0];
    cQueue* mReadQueue = &mQueues[1];
public:
    cDeferredUpdateManager() = default;
    cDeferredUpdateManager(const cDeferredUpdateManager&) = delete;
    cDeferredUpdateManager& operator=(const cDeferredUpdateManager&) = delete;
    cDeferredUpdateManager(cDeferredUpdateManager&&) = delete;
    cDeferredUpdateManager& operator=(cDeferredUpdateManager&&) = delete;

    static constexpr uint64_t notRequested = 0;
    uint64_t request(cDeferredUpdate* requestor);
    void cancel(uint64_t requestID);

    void processUpdates();
};

extern cDeferredUpdateManager theDeferredUpdateManager;

class cDeferredUpdate final
{
    std::function<void()> mCallback;
    uint64_t mRequestID = cDeferredUpdateManager::notRequested;
    cDeferredUpdateManager* mManager = nullptr;
public:
    cDeferredUpdate() = default;
    cDeferredUpdate(const cDeferredUpdate&) = delete;
    cDeferredUpdate& operator=(const cDeferredUpdate&) = delete;
    cDeferredUpdate(cDeferredUpdate&&) = delete;
    cDeferredUpdate& operator=(cDeferredUpdate&&) = delete;

    ~cDeferredUpdate();
    void setup(std::function<void()> callback, cDeferredUpdateManager* manager = &theDeferredUpdateManager);
    void request();
    void cancel();
    bool isPending() const;
    void process();
};
