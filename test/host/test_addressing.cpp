#include "DaliBus.h"

using namespace Dali;

using Addressing = DaliBus;

TEST_F(Addressing, ShortAddress)
{
    Slave &slave = addSlave();
    programShortAddress(12);
    EXPECT_EQ(slave.shortAddress(), 12);

    EXPECT_EQ(query(shortAddr(12), QUERY_CONTROL_GEAR), Answer::yes());
    EXPECT_EQ(query(shortAddr(13), QUERY_CONTROL_GEAR), Answer::none());
}

TEST_F(Addressing, DeleteShortAddress)
{
    Slave &slave = addSlave();
    programShortAddress(12);

    setDtr0(0xFF);
    command(shortAddr(12), DTR_AS_SHORT);
    EXPECT_EQ(slave.shortAddress(), Slave::DALI_SHORT_ADDRESS_NONE);
    EXPECT_EQ(query(shortAddr(12), QUERY_CONTROL_GEAR), Answer::none());
}

TEST_F(Addressing, Groups)
{
    Slave &slave = addSlave();
    command(broadcast(), ADD_TO_GROUP + 3);
    command(broadcast(), ADD_TO_GROUP + 10);
    EXPECT_EQ(slave.groups(), (1 << 3) | (1 << 10));

    EXPECT_EQ(query(broadcast(), QUERY_GROUPS_0_7), Answer::of(0x08));
    EXPECT_EQ(query(broadcast(), QUERY_GROUPS_8_15), Answer::of(0x04));

    EXPECT_EQ(query(group(3), QUERY_CONTROL_GEAR), Answer::yes());
    EXPECT_EQ(query(group(10), QUERY_CONTROL_GEAR), Answer::yes());
    EXPECT_EQ(query(group(4), QUERY_CONTROL_GEAR), Answer::none());

    command(broadcast(), REMOVE_FROM_GROUP + 3);
    EXPECT_EQ(query(group(3), QUERY_CONTROL_GEAR), Answer::none());
}

TEST_F(Addressing, UnaddressedBroadcastOnlyWithoutShortAddress)
{
    addSlave();
    EXPECT_EQ(query(unaddressed(), QUERY_CONTROL_GEAR), Answer::yes());

    programShortAddress(1);
    EXPECT_EQ(query(unaddressed(), QUERY_CONTROL_GEAR), Answer::none());
    EXPECT_EQ(query(broadcast(), QUERY_CONTROL_GEAR), Answer::yes());
}

TEST_F(Addressing, TwoSlavesSeparateShortAddresses)
{
    Slave &a = addSlave();
    programShortAddress(1); // only a has no address yet
    Slave &b = addSlave();
    programShortAddress(2); // only b has no address now

    EXPECT_EQ(a.shortAddress(), 1);
    EXPECT_EQ(b.shortAddress(), 2);

    arc(shortAddr(1), 100);
    arc(shortAddr(2), 200);
    EXPECT_EQ(a.actualLevel(), 100);
    EXPECT_EQ(b.actualLevel(), 200);
    EXPECT_EQ(query(shortAddr(1), QUERY_ACTUAL_LEVEL), Answer::of(100));
    EXPECT_EQ(query(shortAddr(2), QUERY_ACTUAL_LEVEL), Answer::of(200));
}

TEST_F(Addressing, EqualAnswersDoNotCollide)
{
    addSlave();
    addSlave();
    EXPECT_EQ(query(broadcast(), QUERY_CONTROL_GEAR), Answer::yes());
}

TEST_F(Addressing, DifferentAnswersCollide)
{
    addSlave();
    programShortAddress(1);
    addSlave();
    programShortAddress(2);

    arc(shortAddr(1), 100);
    arc(shortAddr(2), 200);
    EXPECT_EQ(query(broadcast(), QUERY_ACTUAL_LEVEL), Answer::collision());
}

TEST_F(Addressing, BroadcastArc)
{
    Slave &a = addSlave();
    Slave &b = addSlave();
    arc(broadcast(), 77);
    EXPECT_EQ(a.actualLevel(), 77);
    EXPECT_EQ(b.actualLevel(), 77);
}
