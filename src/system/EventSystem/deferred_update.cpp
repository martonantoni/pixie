#include "StdAfx.h"

cDeferredUpdateManager theDeferredUpdateManager;

void cDeferredUpdateManager::processUpdates()
{
    std::swap(mWriteQueue, mReadQueue);
    mWriteQueue->mFirstRequestID = mReadQueue->mFirstRequestID + mReadQueue->mRequestors.size() + 1;
    // +1 to make sure that we can always decide which queue a requestID belongs to by comparing it to mFirstRequestID
    for (auto requestor : mReadQueue->mRequestors)
    {
        if(requestor)
            requestor->process();
    }
    mReadQueue->mRequestors.clear();
}

uint64_t cDeferredUpdateManager::request(cDeferredUpdate* requestor)
{
    mWriteQueue->mRequestors.push_back(requestor);
    return mWriteQueue->mFirstRequestID + mWriteQueue->mRequestors.size() - 1;
}

void cDeferredUpdateManager::cancel(uint64_t requestID)
{
    auto& queue = requestID >= mWriteQueue->mFirstRequestID ? *mWriteQueue : *mReadQueue;
    queue.mRequestors[requestID - queue.mFirstRequestID] = nullptr;
}

cDeferredUpdate::~cDeferredUpdate()
{
    cancel();
}

void cDeferredUpdate::setup(std::function<void()> callback, cDeferredUpdateManager* manager)
{
    if (mManager != manager)
        cancel();
    mCallback = std::move(callback);
    mManager = manager;
}

void cDeferredUpdate::request()
{
    if (mRequestID != cDeferredUpdateManager::notRequested || !mManager)
        return; // already requested
    mRequestID = mManager->request(this);
}

void cDeferredUpdate::cancel()
{
    if (mRequestID == cDeferredUpdateManager::notRequested || !mManager)
        return;
    mManager->cancel(mRequestID);
    mRequestID = cDeferredUpdateManager::notRequested;
}

bool cDeferredUpdate::isPending() const
{
    return mRequestID != cDeferredUpdateManager::notRequested;
}

void cDeferredUpdate::process()
{
    mRequestID = cDeferredUpdateManager::notRequested;
    if (mCallback)
        mCallback();
}   

