#include "DaliBus.h"

using namespace Dali;

using Config = DaliBus;

TEST_F(Config, SentOnceIsIgnored)
{
    Slave &slave = addSlave();
    setDtr0(200);
    sendOnce(broadcast(), DTR_AS_MAX);
    EXPECT_EQ(slave.maxLevel(), 254);
}

TEST_F(Config, SentTwiceIsExecuted)
{
    Slave &slave = addSlave();
    setDtr0(200);
    command(broadcast(), DTR_AS_MAX); // master repeats config commands
    EXPECT_EQ(slave.maxLevel(), 200);
    EXPECT_EQ(slave.actualLevel(), 200); // actual level is limited to the new max
}

TEST_F(Config, SecondFrameTooLate)
{
    Slave &slave = addSlave();
    setDtr0(200);
    sendOnce(broadcast(), DTR_AS_MAX);
    TestClock::advance(150000); // > 100 ms
    sendOnce(broadcast(), DTR_AS_MAX);
    EXPECT_EQ(slave.maxLevel(), 254);
}

TEST_F(Config, OtherFrameInBetween)
{
    Slave &slave = addSlave();
    setDtr0(200);
    sendOnce(broadcast(), DTR_AS_MAX);
    query(broadcast(), QUERY_STATUS);
    sendOnce(broadcast(), DTR_AS_MAX);
    EXPECT_EQ(slave.maxLevel(), 254);
}

TEST_F(Config, PairBrokenByFrameToOtherGear)
{
    Slave &slave = addSlave();
    programShortAddress(1);
    setDtr0(200);
    sendOnce(shortAddr(1), DTR_AS_MAX);
    sendOnce(shortAddr(2), QUERY_STATUS);
    sendOnce(shortAddr(1), DTR_AS_MAX);
    EXPECT_EQ(slave.maxLevel(), 254);
}

TEST_F(Config, PairBrokenBy24BitFrame)
{
    Slave &slave = addSlave();
    setDtr0(200);
    sendOnce(broadcast(), DTR_AS_MAX);
    send24BitFrame();
    sendOnce(broadcast(), DTR_AS_MAX);
    EXPECT_EQ(slave.maxLevel(), 254);
}

TEST_F(Config, ArcIsLimitedToMinMax)
{
    Slave &slave = addSlave();
    setDtr0(200);
    command(broadcast(), DTR_AS_MAX);
    setDtr0(50);
    command(broadcast(), DTR_AS_MIN);

    arc(broadcast(), 250);
    EXPECT_EQ(slave.actualLevel(), 200);
    arc(broadcast(), 10);
    EXPECT_EQ(slave.actualLevel(), 50);
    arc(broadcast(), 0);
    EXPECT_EQ(slave.actualLevel(), 0);
}

TEST_F(Config, StepCommands)
{
    Slave &slave = addSlave();
    arc(broadcast(), 100);
    command(broadcast(), STEP_UP);
    EXPECT_EQ(slave.actualLevel(), 101);
    command(broadcast(), STEP_DOWN);
    EXPECT_EQ(slave.actualLevel(), 100);

    command(broadcast(), RECALL_MIN);
    command(broadcast(), STEP_DOWN_AND_OFF);
    EXPECT_EQ(slave.actualLevel(), 0);
    command(broadcast(), ON_AND_STEP_UP);
    EXPECT_EQ(slave.actualLevel(), slave.minLevel());
}

TEST_F(Config, Reset)
{
    Slave &slave = addSlave();
    setDtr0(200);
    command(broadcast(), DTR_AS_MAX);
    command(broadcast(), ADD_TO_GROUP + 1);
    arc(broadcast(), 0);

    command(broadcast(), DEVICE_RESET);
    EXPECT_EQ(slave.maxLevel(), 254);
    EXPECT_EQ(slave.groups(), 0);
    EXPECT_EQ(slave.actualLevel(), 254);
    EXPECT_EQ(slave.longAddress(), Slave::DALI_LONG_ADDRESS_NONE);
}

TEST_F(Config, StoreActualLevelInDtr)
{
    addSlave();
    arc(broadcast(), 123);
    command(broadcast(), ARC_TO_DTR);
    EXPECT_EQ(query(broadcast(), QUERY_DTR), Answer::of(123));
}
