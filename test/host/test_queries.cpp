#include "DaliBus.h"
#include "RecordingOutput.h"
#include "Dali/DeviceTypes/Dt6Led.h"
#include "Dali/DeviceTypes/Dt7Switching.h"

using namespace Dali;

using Queries = DaliBus;

TEST_F(Queries, NoSlaveNoAnswer)
{
    EXPECT_EQ(query(broadcast(), QUERY_CONTROL_GEAR), Answer::none());
}

TEST_F(Queries, ControlGearPresent)
{
    addSlave();
    EXPECT_EQ(query(broadcast(), QUERY_CONTROL_GEAR), Answer::yes());
}

TEST_F(Queries, StatusOfNewSlave)
{
    addSlave();
    // bit 2: lamp on (power on level 254), bit 6: no short address
    EXPECT_EQ(query(broadcast(), QUERY_STATUS), Answer::of(0x44));
}

TEST_F(Queries, LevelsAfterPowerOn)
{
    addSlave();
    EXPECT_EQ(query(broadcast(), QUERY_ACTUAL_LEVEL), Answer::of(254));
    EXPECT_EQ(query(broadcast(), QUERY_MAX_LEVEL), Answer::of(254));
    EXPECT_EQ(query(broadcast(), QUERY_MIN_LEVEL), Answer::of(1));
    EXPECT_EQ(query(broadcast(), QUERY_PHYS_MIN), Answer::of(1));
    EXPECT_EQ(query(broadcast(), QUERY_POWER_ON_LEVEL), Answer::of(254));
}

TEST_F(Queries, Version)
{
    addSlave();
    EXPECT_EQ(query(broadcast(), QUERY_VERSION), Answer::of(0x08));
}

TEST_F(Queries, DtrRoundTrip)
{
    addSlave();
    setDtr0(0x5A);
    setDtr1(0xA5);
    setDtr2(0x3C);
    EXPECT_EQ(query(broadcast(), QUERY_DTR), Answer::of(0x5A));
    EXPECT_EQ(query(broadcast(), QUERY_DTR1), Answer::of(0xA5));
    EXPECT_EQ(query(broadcast(), QUERY_DTR2), Answer::of(0x3C));
}

TEST_F(Queries, RandomAddress)
{
    Slave &slave = addSlave();
    const uint32_t address = slave.longAddress();
    ASSERT_NE(address, Slave::DALI_LONG_ADDRESS_NONE);

    EXPECT_EQ(query(broadcast(), QUERY_ADDRH), Answer::of((address >> 16) & 0xFF));
    EXPECT_EQ(query(broadcast(), QUERY_ADDRM), Answer::of((address >> 8) & 0xFF));
    EXPECT_EQ(query(broadcast(), QUERY_ADDRL), Answer::of(address & 0xFF));
}

TEST_F(Queries, MissingShortAddress)
{
    addSlave();
    EXPECT_EQ(query(broadcast(), QUERY_MISSING_SHORT), Answer::yes());

    programShortAddress(5);
    EXPECT_EQ(query(broadcast(), QUERY_MISSING_SHORT), Answer::none());
}

TEST_F(Queries, DeviceTypeWithoutExtension)
{
    addSlave();
    EXPECT_EQ(query(broadcast(), QUERY_DEVICE_TYPE), Answer::of(0));
}

TEST_F(Queries, DeviceTypeSingle)
{
    RecordingOutput output;
    DeviceTypes::Dt6Led dt6(output);
    addSlave({&dt6});
    EXPECT_EQ(query(broadcast(), QUERY_DEVICE_TYPE), Answer::of(6));
}

TEST_F(Queries, DeviceTypeMultipleWithNext)
{
    RecordingOutput led, relay;
    DeviceTypes::Dt7Switching dt7(relay);
    DeviceTypes::Dt6Led dt6(led);
    addSlave({&dt7, &dt6}); // added unsorted, reported ascending

    EXPECT_EQ(query(broadcast(), QUERY_DEVICE_TYPE), Answer::of(0xFF));
    EXPECT_EQ(query(broadcast(), QUERY_NEXT_DEVTYPE), Answer::of(6));
    EXPECT_EQ(query(broadcast(), QUERY_NEXT_DEVTYPE), Answer::of(7));
    EXPECT_EQ(query(broadcast(), QUERY_NEXT_DEVTYPE), Answer::of(254));
}
