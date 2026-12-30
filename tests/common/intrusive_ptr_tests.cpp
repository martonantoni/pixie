#include <gtest/gtest.h>

#include "pixie/system/IntrusivePtr.h"

namespace IntrusivePtrTests
{

struct cObject : cIntrusiveRefCount
{
    int& destructions;

    explicit cObject(int& count) : destructions(count) {}
    ~cObject() override { ++destructions; }
};

using MutablePtr = tIntrusivePtr<cObject>;
using ConstPtr = tIntrusivePtr<const cObject>;

static_assert(std::is_convertible_v<MutablePtr, ConstPtr>);
static_assert(!std::is_constructible_v<MutablePtr, const ConstPtr&>);
static_assert(!std::is_constructible_v<MutablePtr, ConstPtr&&>);
static_assert(!std::is_assignable_v<MutablePtr&, const ConstPtr&>);
static_assert(!std::is_assignable_v<MutablePtr&, ConstPtr&&>);

TEST(IntrusivePtrTests, createsAndReleasesAConstObject)
{
    int destructions = 0;
    auto object = make_intrusive_ptr<const cObject>(destructions);
    static_assert(std::is_same_v<decltype(*object), const cObject&>);
    EXPECT_EQ(object->GetRefCount(), 1u);
    object.reset();
    EXPECT_EQ(destructions, 1);
}

TEST(IntrusivePtrTests, sharesOwnershipWithAReadOnlyPointer)
{
    int destructions = 0;
    auto object = make_intrusive_ptr<cObject>(destructions);
    ConstPtr view = object;
    EXPECT_EQ(view.get(), object.get());
    EXPECT_EQ(view->GetRefCount(), 2u);
    view = std::move(object);
    EXPECT_FALSE(object);
    EXPECT_EQ(view->GetRefCount(), 1u);
    view.reset();
    EXPECT_EQ(destructions, 1);
}

TEST(IntrusivePtrTests, movesToAConstBasePointer)
{
    int destructions = 0;
    auto object = make_intrusive_ptr<cObject>(destructions);
    tIntrusivePtr<const cIntrusiveRefCount> view = std::move(object);
    EXPECT_FALSE(object);
    EXPECT_EQ(view->GetRefCount(), 1u);
    view.reset();
    EXPECT_EQ(destructions, 1);
}

TEST(IntrusivePtrTests, movingAConstPointerReleasesOnlyTheOldObject)
{
    int destructions = 0;
    ConstPtr view = make_intrusive_ptr<cObject>(destructions);
    auto other = make_intrusive_ptr<cObject>(destructions);
    view = std::move(other);
    EXPECT_FALSE(other);
    EXPECT_EQ(destructions, 1);
    auto& alias = view;
    view = std::move(alias);
    ASSERT_TRUE(view);
    EXPECT_EQ(view->GetRefCount(), 1u);
    view.reset();
    EXPECT_EQ(destructions, 2);
}

}
