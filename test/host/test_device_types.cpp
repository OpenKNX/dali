#include <cmath>

#include "DaliBus.h"
#include "RecordingOutput.h"
#include "Dali/DeviceTypes/Dt6Led.h"
#include "Dali/DeviceTypes/Dt7Switching.h"

using namespace Dali;

using Dt6 = ExtendedCommandDT6;
using Dt7 = ExtendedCommandDT7;

class DeviceTypeTest : public DaliBus
{
  protected:
    RecordingOutput ledOutput;
    RecordingOutput relayOutput;
    DeviceTypes::Dt6Led dt6{ledOutput};
    DeviceTypes::Dt7Switching dt7{relayOutput};
};

// --- ENABLE DEVICE TYPE ---------------------------------------------------

TEST_F(DeviceTypeTest, ExtendedCommandWithoutEnableIsIgnored)
{
    addSlave({&dt6});
    EXPECT_EQ(query(broadcast(), (uint8_t)Dt6::QUERY_EXTENDED_VERSION_NUMBER), Answer::none());
}

TEST_F(DeviceTypeTest, ExtendedCommandForOtherDeviceTypeIsIgnored)
{
    addSlave({&dt6});
    EXPECT_EQ(queryExtended(broadcast(), 7, (uint8_t)Dt7::QUERY_EXTENDED_VERSION_NUMBER), Answer::none());
}

TEST_F(DeviceTypeTest, EnableDeviceTypeOnlyForNextFrame)
{
    addSlave({&dt6});
    enableDeviceType(6);
    query(broadcast(), QUERY_STATUS);
    EXPECT_EQ(query(broadcast(), (uint8_t)Dt6::QUERY_EXTENDED_VERSION_NUMBER), Answer::none());
}

TEST_F(DeviceTypeTest, EnableDeviceTypeSurvivesCommandToOtherGear)
{
    // IEC 62386-102 9.7.1, 209 12.7.3.1: a command to another control gear is not accepted
    addSlave({&dt6});
    programShortAddress(1);
    enableDeviceType(6);
    sendOnce(shortAddr(2), QUERY_STATUS);
    sendOnce(group(5), QUERY_STATUS);
    EXPECT_EQ(query(broadcast(), (uint8_t)Dt6::QUERY_EXTENDED_VERSION_NUMBER), Answer::of(2));
}

TEST_F(DeviceTypeTest, EnableDeviceTypeSurvives24BitFrame)
{
    addSlave({&dt6});
    enableDeviceType(6);
    send24BitFrame();
    EXPECT_EQ(query(broadcast(), (uint8_t)Dt6::QUERY_EXTENDED_VERSION_NUMBER), Answer::of(2));
}

TEST_F(DeviceTypeTest, EnableDeviceTypeCancelledBySpecialCommand)
{
    // special commands are accepted by all control gear (IEC 62386-102 9.7.6): set DTRs before EDT
    addSlave({&dt6});
    enableDeviceType(6);
    setDtr0(1);
    EXPECT_EQ(query(broadcast(), (uint8_t)Dt6::QUERY_EXTENDED_VERSION_NUMBER), Answer::none());
}

TEST_F(DeviceTypeTest, EnableDeviceTypeCancelledByDirectArc)
{
    addSlave({&dt6});
    enableDeviceType(6);
    arc(broadcast(), 100);
    EXPECT_EQ(query(broadcast(), (uint8_t)Dt6::QUERY_EXTENDED_VERSION_NUMBER), Answer::none());
}

TEST_F(DeviceTypeTest, SlaveWithTwoDeviceTypes)
{
    addSlave({&dt6, &dt7});
    EXPECT_EQ(queryExtended(broadcast(), 6, (uint8_t)Dt6::QUERY_EXTENDED_VERSION_NUMBER), Answer::of(2));
    EXPECT_EQ(queryExtended(broadcast(), 7, (uint8_t)Dt7::QUERY_EXTENDED_VERSION_NUMBER), Answer::of(1));
}

TEST_F(DeviceTypeTest, ProcessReachesOutputs)
{
    Slave &slave = addSlave({&dt6, &dt7});
    slave.process();
    slave.process();
    EXPECT_EQ(ledOutput.processCount, 2);
    EXPECT_EQ(relayOutput.processCount, 2);
}

// --- DT6 ------------------------------------------------------------------

TEST_F(DeviceTypeTest, Dt6InitialisesOutputWithPowerOnLevel)
{
    addSlave({&dt6});
    EXPECT_EQ(ledOutput.initCount, 1);
    EXPECT_FLOAT_EQ(ledOutput.last(), 1.0f);
}

TEST_F(DeviceTypeTest, Dt6Queries)
{
    addSlave({&dt6});
    EXPECT_EQ(queryExtended(broadcast(), 6, (uint8_t)Dt6::QUERY_EXTENDED_VERSION_NUMBER), Answer::of(2));
    EXPECT_EQ(queryExtended(broadcast(), 6, (uint8_t)Dt6::QUERY_CONTROL_GEAR_TYPE), Answer::of(0x01));
    EXPECT_EQ(queryExtended(broadcast(), 6, (uint8_t)Dt6::QUERY_DIMMING_CURVE), Answer::of(0));
    EXPECT_EQ(queryExtended(broadcast(), 6, (uint8_t)Dt6::QUERY_FEATURES), Answer::of(0));
    EXPECT_EQ(queryExtended(broadcast(), 6, (uint8_t)Dt6::QUERY_FAILURE_STATUS), Answer::of(0));
    EXPECT_EQ(queryExtended(broadcast(), 6, (uint8_t)Dt6::QUERY_LOAD_DECREASE), Answer::none());
    EXPECT_EQ(queryExtended(broadcast(), 6, (uint8_t)Dt6::QUERY_MIN_FAST_FADE_TIME), Answer::of(0));
}

TEST_F(DeviceTypeTest, Dt6StandardCurve)
{
    addSlave({&dt6});
    arc(broadcast(), 0);
    EXPECT_FLOAT_EQ(ledOutput.last(), 0.0f);
    arc(broadcast(), 1);
    EXPECT_NEAR(ledOutput.last(), 0.001f, 1e-6); // 0.1 %
    arc(broadcast(), 170);
    EXPECT_NEAR(ledOutput.last(), std::pow(10.0f, (169 / (253.0f / 3.0f)) - 1.0f) / 100.0f, 1e-6);
    arc(broadcast(), 254);
    EXPECT_FLOAT_EQ(ledOutput.last(), 1.0f);
}

TEST_F(DeviceTypeTest, Dt6SelectLinearCurve)
{
    addSlave({&dt6});
    arc(broadcast(), 127);
    setDtr0(DeviceTypes::Dt6Led::DIMMING_CURVE_LINEAR);
    extendedConfig(broadcast(), 6, (uint8_t)Dt6::SELECT_DIMMING_CURVE);

    EXPECT_EQ(queryExtended(broadcast(), 6, (uint8_t)Dt6::QUERY_DIMMING_CURVE), Answer::of(1));
    EXPECT_NEAR(ledOutput.last(), 127 / 254.0f, 1e-6);
}

TEST_F(DeviceTypeTest, Dt6ConfigSentOnceIsIgnored)
{
    addSlave({&dt6});
    setDtr0(DeviceTypes::Dt6Led::DIMMING_CURVE_LINEAR);
    enableDeviceType(6);
    sendOnce(broadcast(), (uint8_t)Dt6::SELECT_DIMMING_CURVE);
    EXPECT_EQ(queryExtended(broadcast(), 6, (uint8_t)Dt6::QUERY_DIMMING_CURVE), Answer::of(0));
}

TEST_F(DeviceTypeTest, Dt6ConfigWithEnableBeforeEachFrameIsIgnored)
{
    // EDT, cmd, EDT, cmd: the second EDT is a frame between the two halves (IEC 62386-101 9.4, 209 12.7.3.2)
    addSlave({&dt6});
    setDtr0(DeviceTypes::Dt6Led::DIMMING_CURVE_LINEAR);
    enableDeviceType(6);
    sendOnce(broadcast(), (uint8_t)Dt6::SELECT_DIMMING_CURVE);
    enableDeviceType(6);
    sendOnce(broadcast(), (uint8_t)Dt6::SELECT_DIMMING_CURVE);
    EXPECT_EQ(queryExtended(broadcast(), 6, (uint8_t)Dt6::QUERY_DIMMING_CURVE), Answer::of(0));
}

TEST_F(DeviceTypeTest, Dt6ConfigFromMasterWithoutSendTwiceIsIgnored)
{
    addSlave({&dt6});
    setDtr0(DeviceTypes::Dt6Led::DIMMING_CURVE_LINEAR);
    master.sendExtendedCommand(0x3F, 6, (uint8_t)Dt6::SELECT_DIMMING_CURVE, true, false, false);
    run();
    EXPECT_EQ(queryExtended(broadcast(), 6, (uint8_t)Dt6::QUERY_DIMMING_CURVE), Answer::of(0));
}

TEST_F(DeviceTypeTest, Dt6ConfigPairBrokenByFrameToOtherGear)
{
    addSlave({&dt6});
    programShortAddress(1);
    setDtr0(DeviceTypes::Dt6Led::DIMMING_CURVE_LINEAR);
    enableDeviceType(6);
    sendOnce(shortAddr(1), (uint8_t)Dt6::SELECT_DIMMING_CURVE);
    sendOnce(shortAddr(2), QUERY_STATUS);
    sendOnce(shortAddr(1), (uint8_t)Dt6::SELECT_DIMMING_CURVE);
    EXPECT_EQ(queryExtended(broadcast(), 6, (uint8_t)Dt6::QUERY_DIMMING_CURVE), Answer::of(0));
}

TEST_F(DeviceTypeTest, Dt6ResetRestoresStandardCurve)
{
    addSlave({&dt6});
    setDtr0(DeviceTypes::Dt6Led::DIMMING_CURVE_LINEAR);
    extendedConfig(broadcast(), 6, (uint8_t)Dt6::SELECT_DIMMING_CURVE);
    command(broadcast(), DEVICE_RESET);
    EXPECT_EQ(queryExtended(broadcast(), 6, (uint8_t)Dt6::QUERY_DIMMING_CURVE), Answer::of(0));
}

// --- DT7 ------------------------------------------------------------------

TEST_F(DeviceTypeTest, Dt7DefaultThresholds)
{
    addSlave({&dt7});
    EXPECT_EQ(relayOutput.initCount, 1);
    EXPECT_TRUE(dt7.on()); // power on level 254
    EXPECT_FLOAT_EQ(relayOutput.last(), 1.0f);

    arc(broadcast(), 0);
    EXPECT_FALSE(dt7.on());
    EXPECT_FLOAT_EQ(relayOutput.last(), 0.0f);

    arc(broadcast(), 1);
    EXPECT_TRUE(dt7.on());
}

TEST_F(DeviceTypeTest, Dt7Queries)
{
    addSlave({&dt7});
    EXPECT_EQ(queryExtended(broadcast(), 7, (uint8_t)Dt7::QUERY_EXTENDED_VERSION_NUMBER), Answer::of(1));
    EXPECT_EQ(queryExtended(broadcast(), 7, (uint8_t)Dt7::QUERY_UP_SWITCH_ON_THRESHOLD), Answer::of(0x01));
    EXPECT_EQ(queryExtended(broadcast(), 7, (uint8_t)Dt7::QUERY_UP_SWITCH_OFF_THRESHOLD), Answer::of(0xFF));
    EXPECT_EQ(queryExtended(broadcast(), 7, (uint8_t)Dt7::QUERY_DOWN_SWITCH_ON_THRESHOLD), Answer::of(0xFF));
    EXPECT_EQ(queryExtended(broadcast(), 7, (uint8_t)Dt7::QUERY_DOWN_SWITCH_OFF_THRESHOLD), Answer::of(0x00));
    EXPECT_EQ(queryExtended(broadcast(), 7, (uint8_t)Dt7::QUERY_ERROR_HOLD_OFF_TIME), Answer::of(0x00));
    EXPECT_EQ(queryExtended(broadcast(), 7, (uint8_t)Dt7::QUERY_FEATURES), Answer::of(0x00));
}

TEST_F(DeviceTypeTest, Dt7UpSwitchOnThreshold)
{
    addSlave({&dt7});
    arc(broadcast(), 0);

    setDtr0(100);
    extendedConfig(broadcast(), 7, (uint8_t)Dt7::STORE_DTR_AS_UP_SWITCH_ON_THRESHOLD);
    EXPECT_EQ(queryExtended(broadcast(), 7, (uint8_t)Dt7::QUERY_UP_SWITCH_ON_THRESHOLD), Answer::of(100));

    arc(broadcast(), 50);
    EXPECT_FALSE(dt7.on());
    arc(broadcast(), 120);
    EXPECT_TRUE(dt7.on());
}

TEST_F(DeviceTypeTest, Dt7DownSwitchOffThreshold)
{
    addSlave({&dt7});
    setDtr0(80);
    extendedConfig(broadcast(), 7, (uint8_t)Dt7::STORE_DTR_AS_DOWN_SWITCH_OFF_THRESHOLD);

    arc(broadcast(), 120);
    EXPECT_TRUE(dt7.on());
    arc(broadcast(), 90);
    EXPECT_TRUE(dt7.on());
    arc(broadcast(), 70);
    EXPECT_FALSE(dt7.on());
}

TEST_F(DeviceTypeTest, Dt7ResetRestoresThresholds)
{
    addSlave({&dt7});
    setDtr0(100);
    extendedConfig(broadcast(), 7, (uint8_t)Dt7::STORE_DTR_AS_UP_SWITCH_ON_THRESHOLD);
    command(broadcast(), DEVICE_RESET);
    EXPECT_EQ(queryExtended(broadcast(), 7, (uint8_t)Dt7::QUERY_UP_SWITCH_ON_THRESHOLD), Answer::of(0x01));
}
