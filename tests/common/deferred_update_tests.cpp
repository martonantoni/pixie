#include <gtest/gtest.h>

#include "pixie/system/CommonInclude_System.h"

namespace DeferredUpdateTests
{

TEST(deferred_update, update_gets_called)
{
    cDeferredUpdateManager manager;

    cDeferredUpdate requestor;
    int callCount = 0;
    requestor.setup([&]()
        {
            ++callCount;
        }, &manager);
    requestor.request();
    manager.processUpdates();
    EXPECT_EQ(callCount, 1);
}

TEST(deferred_update, update_not_gets_called_second_time)
{
    cDeferredUpdateManager manager;
    cDeferredUpdate requestor;
    int callCount = 0;
    requestor.setup([&]()
        {
            ++callCount;
        }, &manager);
    requestor.request();
    manager.processUpdates();
    EXPECT_EQ(callCount, 1);
    manager.processUpdates();
    EXPECT_EQ(callCount, 1);
    manager.processUpdates();
    EXPECT_EQ(callCount, 1);
}

TEST(deferred_update, multiple_requests_get_coalesced)
{
    cDeferredUpdateManager manager;
    cDeferredUpdate requestor;
    int callCount = 0;

    requestor.setup([&]() { ++callCount; }, &manager);

    requestor.request();
    requestor.request();
    requestor.request();

    EXPECT_TRUE(requestor.isPending());

    manager.processUpdates();

    EXPECT_EQ(callCount, 1);
    EXPECT_FALSE(requestor.isPending());
}

TEST(deferred_update, can_request_again_during_callback)
{
    cDeferredUpdateManager manager;
    cDeferredUpdate requestor;
    int callCount = 0;

    requestor.setup([&]()
        {
            ++callCount;
            if (callCount == 1)
                requestor.request();
        }, &manager);

    requestor.request();

    manager.processUpdates();
    EXPECT_EQ(callCount, 1);
    EXPECT_TRUE(requestor.isPending());

    manager.processUpdates();
    EXPECT_EQ(callCount, 2);
    EXPECT_FALSE(requestor.isPending());

    manager.processUpdates();
    EXPECT_EQ(callCount, 2);
}

TEST(deferred_update, can_cancel_another_pending_update)
{
    cDeferredUpdateManager manager;
    cDeferredUpdate first;
    cDeferredUpdate second;
    int callCount = 0;

    first.setup([&]() { second.cancel(); }, &manager);
    second.setup([&]() { ++callCount; }, &manager);

    first.request();
    second.request();

    manager.processUpdates();

    EXPECT_EQ(callCount, 0);
    EXPECT_FALSE(second.isPending());

    second.request();
    manager.processUpdates();

    EXPECT_EQ(callCount, 1);
}

TEST(deferred_update, multiple_requestors)
{
    cDeferredUpdateManager manager;
    cDeferredUpdate first;
    cDeferredUpdate second;
    cDeferredUpdate third;

    std::vector<int> calls;

    first.setup([&]() { calls.push_back(1); }, &manager);
    second.setup([&]() { calls.push_back(2); }, &manager);
    third.setup([&]() { calls.push_back(3); }, &manager);

    second.request();
    first.request();
    third.request();
    first.request();
    second.request();

    EXPECT_TRUE(first.isPending());
    EXPECT_TRUE(second.isPending());
    EXPECT_TRUE(third.isPending());
    EXPECT_TRUE(calls.empty());

    manager.processUpdates();

    EXPECT_EQ(calls, (std::vector<int>{2, 1, 3}));

    EXPECT_FALSE(first.isPending());
    EXPECT_FALSE(second.isPending());
    EXPECT_FALSE(third.isPending());

    calls.clear();

    third.request();
    second.request();

    manager.processUpdates();

    EXPECT_EQ(calls, (std::vector<int>{3, 2}));

    EXPECT_FALSE(first.isPending());
    EXPECT_FALSE(second.isPending());
    EXPECT_FALSE(third.isPending());

    calls.clear();

    manager.processUpdates();

    EXPECT_TRUE(calls.empty());
}

TEST(deferred_update, destruction_while_pending)
{
    cDeferredUpdateManager manager;
    int callCount = 0;

    {
        cDeferredUpdate requestor;
        requestor.setup([&]() { ++callCount; }, &manager);
        requestor.request();

        EXPECT_TRUE(requestor.isPending());
    }

    manager.processUpdates();
    EXPECT_EQ(callCount, 0);
}

TEST(deferred_update, destruction_during_processing)
{
    cDeferredUpdateManager manager;
    cDeferredUpdate first;
    auto second = std::make_unique<cDeferredUpdate>();
    cDeferredUpdate third;

    int callCount = 0;

    first.setup([&]()
        {
            second.reset();
        }, &manager);

    second->setup([&]() { ++callCount; }, &manager);
    third.setup([&]() { callCount += 10; }, &manager);

    first.request();
    second->request();
    third.request();

    manager.processUpdates();

    EXPECT_EQ(second, nullptr);
    EXPECT_EQ(callCount, 10);
    EXPECT_FALSE(first.isPending());
    EXPECT_FALSE(third.isPending());
}

TEST(deferred_update, cancel_and_request_again)
{
    cDeferredUpdateManager manager;
    cDeferredUpdate first;
    cDeferredUpdate second;

    std::vector<int> calls;

    first.setup([&]() { calls.push_back(1); }, &manager);
    second.setup([&]() { calls.push_back(2); }, &manager);

    first.request();
    second.request();

    first.cancel();
    EXPECT_FALSE(first.isPending());

    first.request();
    EXPECT_TRUE(first.isPending());

    manager.processUpdates();

    EXPECT_EQ(calls, (std::vector<int>{2, 1}));
    EXPECT_FALSE(first.isPending());
    EXPECT_FALSE(second.isPending());

    manager.processUpdates();
    EXPECT_EQ(calls, (std::vector<int>{2, 1}));
}

TEST(deferred_update, cancel_write_queue_during_processing)
{
    cDeferredUpdateManager manager;
    cDeferredUpdate first;
    cDeferredUpdate second;
    cDeferredUpdate third;
    cDeferredUpdate fourth;

    std::vector<int> calls;

    first.setup([&]()
        {
            calls.push_back(1);

            third.request();
            fourth.request();

            EXPECT_TRUE(third.isPending());
            third.cancel();
            EXPECT_FALSE(third.isPending());
        }, &manager);

    second.setup([&]() { calls.push_back(2); }, &manager);
    third.setup([&]() { calls.push_back(3); }, &manager);
    fourth.setup([&]() { calls.push_back(4); }, &manager);

    first.request();
    second.request();

    manager.processUpdates();

    EXPECT_EQ(calls, (std::vector<int>{1, 2}));
    EXPECT_FALSE(third.isPending());
    EXPECT_TRUE(fourth.isPending());

    manager.processUpdates();

    EXPECT_EQ(calls, (std::vector<int>{1, 2, 4}));
    EXPECT_FALSE(fourth.isPending());

    manager.processUpdates();

    EXPECT_EQ(calls, (std::vector<int>{1, 2, 4}));
}


TEST(deferred_update, randomized_stress_test)
{
    cDeferredUpdateManager manager;

    constexpr int requestorCount = 128;
    constexpr int iterationCount = 100000;

    std::mt19937 random(12345);

    std::array<std::unique_ptr<cDeferredUpdate>,
        requestorCount> requestors;

    std::vector<int> expectedCalls;
    std::vector<int> actualCalls;

    auto createRequestor = [&](int index)
        {
            requestors[index] =
                std::make_unique<cDeferredUpdate>();

            requestors[index]->setup([&, index]()
                {
                    actualCalls.push_back(index);
                }, &manager);
        };

    auto cancelExpected = [&](int index)
        {
            std::erase(expectedCalls, index);
        };

    auto process = [&]()
        {
            actualCalls.clear();
            manager.processUpdates();

            EXPECT_EQ(actualCalls, expectedCalls);

            expectedCalls.clear();
        };

    for (int i = 0; i < requestorCount; ++i)
        createRequestor(i);

    for (int iteration = 0;
        iteration < iterationCount; ++iteration)
    {
        SCOPED_TRACE(iteration);

        int index = random() % requestorCount;
        int operation = random() % 32;

        auto& requestor = requestors[index];

        if (operation < 20)
        {
            // Request an update, including duplicate requests.
            if (requestor)
            {
                requestor->request();

                if (std::ranges::find(expectedCalls, index)
                    == expectedCalls.end())
                {
                    expectedCalls.push_back(index);
                }
            }
        }
        else if (operation < 26)
        {
            // Cancel an update.
            if (requestor)
            {
                requestor->cancel();
                cancelExpected(index);
            }
        }
        else if (operation < 31)
        {
            // Destroy or recreate a requestor.
            if (requestor)
            {
                requestor.reset();
                cancelExpected(index);
            }
            else
            {
                createRequestor(index);
            }
        }
        else
        {
            // Process all pending updates.
            process();
        }

        // Verify the pending state independently.
        for (int i = 0; i < requestorCount; ++i)
        {
            if (!requestors[i])
                continue;

            bool expectedPending =
                std::ranges::find(expectedCalls, i)
                != expectedCalls.end();

            ASSERT_EQ(
                requestors[i]->isPending(),
                expectedPending)
                << "Requestor index: " << i;
        }
    }

    process();

    actualCalls.clear();
    manager.processUpdates();
    EXPECT_TRUE(actualCalls.empty());
}


} // namespace DeferredUpdateTests

