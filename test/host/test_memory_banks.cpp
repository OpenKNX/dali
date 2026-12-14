#include "DaliBus.h"
#include "Dali/MemoryBanks/Bank1.h"
#include "Dali/Storage/Ram.h"

using namespace Dali;

/** Memory banks, IEC 62386-102 9.10. */
class MemoryBanksTest : public DaliBus
{
  protected:
    BusUnitInfo unit;
    Storage::Ram storage;
    std::deque<std::unique_ptr<MemoryBanks::Bank1>> banks;

    void SetUp() override
    {
        DaliBus::SetUp();
        unit.setGtin(0x0123456789ABULL);
        unit.setId(0x1122334455667788ULL);
        unit.firmwareMajor = 1;
        unit.firmwareMinor = 2;
        unit.hardwareMajor = 3;
        unit.hardwareMinor = 4;
        unit.controlGearUnits = 2;
    }

    /** Slave with bank 0 and 1, storage and bus unit index. */
    Slave &addGear(uint8_t index = 0, bool withBank1 = true)
    {
        return addSlaveWith([this, index, withBank1](Slave &slave) {
            slave.busUnit(unit, index);
            slave.storage(storage);
            if (withBank1)
            {
                banks.push_back(std::make_unique<MemoryBanks::Bank1>());
                slave.addMemoryBank(*banks.back());
            }
        });
    }

    Answer read(Addr a = broadcast()) { return query(a, READ_MEMORY_LOCATION); }
    Answer write(uint8_t data) { return querySpecial(SpecialCommand::WRITE_MEMORY_LOCATION, data); }
    void select(uint8_t bank, uint8_t location)
    {
        setDtr1(bank);
        setDtr0(location);
    }
    void enableWrite(Addr a = broadcast()) { command(a, ENABLE_WRITE_MEMORY); }
    /** Unlocks bank 1, DTR0 is 0x03 afterwards. */
    void unlockBank1(Addr a = broadcast())
    {
        select(1, 0x02);
        enableWrite(a);
        ASSERT_EQ(write(0x55), Answer::of(0x55));
    }
};

TEST_F(MemoryBanksTest, Bank0Header)
{
    addGear();
    select(0, 0x00);
    EXPECT_EQ(read(), Answer::of(0x7F)); // last accessible location
    EXPECT_EQ(read(), Answer::none());   // 0x01 reserved
    EXPECT_EQ(read(), Answer::of(1));    // last accessible memory bank
    EXPECT_EQ(query(broadcast(), QUERY_DTR), Answer::of(0x03));
}

TEST_F(MemoryBanksTest, Bank0WithoutFurtherBanks)
{
    addGear(0, false);
    select(0, 0x02);
    EXPECT_EQ(read(), Answer::of(0));
}

TEST_F(MemoryBanksTest, Bank0WithoutBusUnitInfo)
{
    addSlave();
    select(0, 0x19);
    EXPECT_EQ(read(), Answer::of(1)); // one control gear unit
    EXPECT_EQ(read(), Answer::of(0)); // index
}

TEST_F(MemoryBanksTest, Bank0Content)
{
    addGear(1);
    select(0, 0x03);
    const uint8_t expected[] = {
        0x01, 0x23, 0x45, 0x67, 0x89, 0xAB,             // 0x03-0x08 GTIN
        1, 2,                                           // 0x09/0x0A firmware
        0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, // 0x0B-0x12 id
        3, 4,                                           // 0x13/0x14 hardware
        0x08, 0x08,                                     // 0x15/0x16 101/102 version
        0xFF,                                           // 0x17 no 103
        0,                                              // 0x18 control devices
        2,                                              // 0x19 control gear units
        1,                                              // 0x1A index
    };
    for (uint8_t value : expected) EXPECT_EQ(read(), Answer::of(value));
    EXPECT_EQ(read(), Answer::none()); // 0x1B not implemented
    EXPECT_EQ(query(broadcast(), QUERY_DTR), Answer::of(0x1C));
}

TEST_F(MemoryBanksTest, Version102EqualsQueryVersion)
{
    addGear();
    select(0, 0x16);
    EXPECT_EQ(read(), query(broadcast(), QUERY_VERSION));
}

TEST_F(MemoryBanksTest, UnimplementedBankIsDiscarded)
{
    addGear();
    select(7, 0x00);
    EXPECT_EQ(read(), Answer::none());
    EXPECT_EQ(query(broadcast(), QUERY_DTR), Answer::of(0x00)); // not incremented
}

TEST_F(MemoryBanksTest, AboveLastLocation)
{
    addGear();
    select(0, 0x80);
    EXPECT_EQ(read(), Answer::none());
    EXPECT_EQ(query(broadcast(), QUERY_DTR), Answer::of(0x81)); // incremented
}

TEST_F(MemoryBanksTest, Location0xFFDoesNotIncrement)
{
    addGear();
    select(0, 0xFF);
    EXPECT_EQ(read(), Answer::none());
    EXPECT_EQ(query(broadcast(), QUERY_DTR), Answer::of(0xFF));
}

TEST_F(MemoryBanksTest, Bank1FactoryValuesAndLock)
{
    addGear();
    select(1, 0x00);
    EXPECT_EQ(read(), Answer::of(0x10));
    EXPECT_EQ(read(), Answer::none());   // indicator byte not implemented
    EXPECT_EQ(read(), Answer::of(0xFF)); // locked after power on
    for (int i = 0x03; i <= 0x10; i++) EXPECT_EQ(read(), Answer::of(0xFF));
    EXPECT_EQ(read(), Answer::none()); // 0x11 above last location
}

TEST_F(MemoryBanksTest, WriteWithoutEnableIsDiscarded)
{
    addGear();
    select(1, 0x02);
    EXPECT_EQ(write(0x55), Answer::none());
    EXPECT_EQ(query(broadcast(), QUERY_DTR), Answer::of(0x02)); // discarded: not incremented
    select(1, 0x02);
    EXPECT_EQ(read(), Answer::of(0xFF));
}

TEST_F(MemoryBanksTest, WriteSequence)
{
    Slave &slave = addGear();
    unlockBank1();
    EXPECT_EQ(slave.dtr0(), 0x03);
    for (uint8_t v = 0x10; v < 0x16; v++) EXPECT_EQ(write(v), Answer::of(v)); // OEM GTIN 0x03-0x08
    EXPECT_EQ(slave.dtr0(), 0x09);

    select(1, 0x03);
    for (uint8_t v = 0x10; v < 0x16; v++) EXPECT_EQ(read(), Answer::of(v));
}

TEST_F(MemoryBanksTest, LockedWriteAnswersNoAndIncrements)
{
    Slave &slave = addGear();
    select(1, 0x03);
    enableWrite();
    EXPECT_EQ(write(0x42), Answer::none());
    EXPECT_EQ(slave.dtr0(), 0x04);
    select(1, 0x03);
    EXPECT_EQ(read(), Answer::of(0xFF));
}

TEST_F(MemoryBanksTest, LockAgain)
{
    addGear();
    unlockBank1();
    select(1, 0x02);
    enableWrite();
    EXPECT_EQ(write(0xFF), Answer::of(0xFF)); // lock byte is always writable
    EXPECT_EQ(write(0x42), Answer::none());   // 0x03 locked again
}

TEST_F(MemoryBanksTest, WriteRomAnswersNo)
{
    addGear();
    select(1, 0x00);
    enableWrite();
    EXPECT_EQ(write(0x20), Answer::none()); // last location: ROM
    select(0, 0x02);
    enableWrite();
    EXPECT_EQ(write(0x55), Answer::none()); // bank 0 has no lock byte
    select(0, 0x02);
    EXPECT_EQ(read(), Answer::of(1));
}

TEST_F(MemoryBanksTest, WriteNoReply)
{
    addGear();
    unlockBank1();
    EXPECT_EQ(querySpecial(SpecialCommand::WRITE_MEMORY_LOCATION_NOREPLY, 0x42), Answer::none());
    select(1, 0x03);
    EXPECT_EQ(read(), Answer::of(0x42));
}

TEST_F(MemoryBanksTest, DtrAndQueryDtrKeepWriteEnabled)
{
    Slave &slave = addGear();
    enableWrite();
    setDtr0(0x02);
    setDtr1(1);
    setDtr2(0);
    query(broadcast(), QUERY_DTR);
    query(broadcast(), QUERY_DTR1);
    query(broadcast(), QUERY_DTR2);
    EXPECT_TRUE(slave.writeEnabled());
    EXPECT_EQ(write(0x55), Answer::of(0x55));
}

TEST_F(MemoryBanksTest, OtherCommandDisablesWrite)
{
    Slave &slave = addGear();
    select(1, 0x02);
    enableWrite();
    EXPECT_TRUE(slave.writeEnabled());
    query(broadcast(), QUERY_STATUS);
    EXPECT_FALSE(slave.writeEnabled());
    EXPECT_EQ(write(0x55), Answer::none());
}

TEST_F(MemoryBanksTest, ReadDisablesWrite)
{
    Slave &slave = addGear();
    select(1, 0x02);
    enableWrite();
    read();
    EXPECT_FALSE(slave.writeEnabled());
}

TEST_F(MemoryBanksTest, OtherSpecialCommandDisablesWrite)
{
    Slave &slave = addGear();
    enableWrite();
    enableDeviceType(6);
    EXPECT_FALSE(slave.writeEnabled());
}

TEST_F(MemoryBanksTest, EnableWriteMemorySentOnce)
{
    Slave &slave = addGear();
    sendOnce(broadcast(), ENABLE_WRITE_MEMORY);
    EXPECT_FALSE(slave.writeEnabled());
}

TEST_F(MemoryBanksTest, EnableWriteMemoryOnlyForAddressedGear)
{
    Slave &a = addGear(0);
    programShortAddress(1);
    Slave &b = addGear(1);
    programShortAddress(2);
    unlockBank1(shortAddr(2));
    EXPECT_FALSE(a.writeEnabled());
    EXPECT_TRUE(b.writeEnabled());
    EXPECT_EQ(write(0x42), Answer::of(0x42)); // only b answers

    select(1, 0x03);
    EXPECT_EQ(read(shortAddr(1)), Answer::of(0xFF));
    select(1, 0x03);
    EXPECT_EQ(read(shortAddr(2)), Answer::of(0x42));
}

TEST_F(MemoryBanksTest, IndexOfLogicalUnits)
{
    addGear(0);
    programShortAddress(1);
    addGear(1);
    programShortAddress(2);
    select(0, 0x1A);
    EXPECT_EQ(read(shortAddr(1)), Answer::of(0));
    select(0, 0x1A);
    EXPECT_EQ(read(shortAddr(2)), Answer::of(1));
    select(0, 0x1A);
    EXPECT_EQ(read(broadcast()), Answer::collision()); // 9.10.7 example
}

TEST_F(MemoryBanksTest, ResetMemoryBankOnlyWhenUnlocked)
{
    addGear();
    unlockBank1();
    write(0x42);
    setDtr0(0);
    command(broadcast(), RESET_MEM);
    select(1, 0x02);
    EXPECT_EQ(read(), Answer::of(0xFF)); // locked again
    EXPECT_EQ(read(), Answer::of(0x42)); // OEM data: reset value "no change"
}

TEST_F(MemoryBanksTest, ResetMemoryBankOtherBankNumber)
{
    addGear();
    unlockBank1();
    setDtr0(2); // bank 2 is not implemented
    command(broadcast(), RESET_MEM);
    select(1, 0x02);
    EXPECT_EQ(read(), Answer::of(0x55)); // bank 1 still unlocked
    setDtr0(1);
    command(broadcast(), RESET_MEM);
    select(1, 0x02);
    EXPECT_EQ(read(), Answer::of(0xFF));
}

TEST_F(MemoryBanksTest, ResetMemoryBankSentOnce)
{
    addGear();
    unlockBank1();
    setDtr0(0);
    sendOnce(broadcast(), RESET_MEM);
    select(1, 0x02);
    EXPECT_EQ(read(), Answer::of(0x55));
}

TEST_F(MemoryBanksTest, DeferredSave)
{
    Slave &slave = addGear();
    unlockBank1();
    write(0x42);
    slave.process();
    EXPECT_EQ(storage.writes, 0u); // not saved immediately

    TestClock::advance(DALI_NVM_SAVE_DELAY_US + 1000);
    slave.process();
    EXPECT_EQ(storage.writes, 1u);
    EXPECT_TRUE(storage.contains("g0mb1"));

    TestClock::advance(DALI_NVM_SAVE_DELAY_US + 1000);
    slave.process();
    EXPECT_EQ(storage.writes, 1u); // nothing changed
}

TEST_F(MemoryBanksTest, SameValueIsNotSaved)
{
    Slave &slave = addGear();
    unlockBank1();
    write(0xFF); // factory value
    TestClock::advance(DALI_NVM_SAVE_DELAY_US + 1000);
    slave.process();
    EXPECT_EQ(storage.writes, 0u);
}

TEST_F(MemoryBanksTest, FlushSavesImmediately)
{
    Slave &slave = addGear();
    unlockBank1();
    write(0x42);
    slave.flush();
    EXPECT_EQ(storage.writes, 1u);
}

/** Power cycle: a new slave on a new bus with the same storage. */
static uint8_t readAfterPowerCycle(Storage::Base &storage, uint8_t index, uint8_t location)
{
    DataLinkLayer::Loop dll;
    MemoryBanks::Bank1 bank;
    BusUnitInfo unit;
    Slave slave(dll);
    slave.busUnit(unit, index);
    slave.storage(storage);
    slave.addMemoryBank(bank);
    slave.init();
    uint8_t value = 0;
    EXPECT_TRUE(bank.read(location, value));
    EXPECT_TRUE(bank.locked()); // lock byte is RAM: locked after power on
    return value;
}

TEST_F(MemoryBanksTest, RestoredAfterPowerCycle)
{
    Slave &slave = addGear();
    unlockBank1();
    write(0x42);
    write(0x43);
    slave.flush();
    EXPECT_EQ(readAfterPowerCycle(storage, 0, 0x03), 0x42);
    EXPECT_EQ(readAfterPowerCycle(storage, 0, 0x04), 0x43);
    EXPECT_EQ(readAfterPowerCycle(storage, 1, 0x03), 0xFF); // other logical unit
}

TEST_F(MemoryBanksTest, DamagedRecordGivesFactoryValues)
{
    Slave &slave = addGear();
    unlockBank1();
    write(0x42);
    slave.flush();
    std::vector<uint8_t> *raw = storage.raw("g0mb1");
    ASSERT_NE(raw, nullptr);
    raw->back() ^= 0x01;
    EXPECT_EQ(readAfterPowerCycle(storage, 0, 0x03), 0xFF);
}

TEST_F(MemoryBanksTest, MasterHelpers)
{
    addGear();
    master.selectMemoryLocation(1, 0x02);
    master.sendEnableWriteMemory(0x3F, true);
    run();
    EXPECT_EQ(waitAnswer(master.sendWriteMemoryLocation(0x55)), Answer::of(0x55));
    EXPECT_EQ(waitAnswer(master.sendWriteMemoryLocation(0x99)), Answer::of(0x99));
    master.selectMemoryLocation(1, 0x03);
    EXPECT_EQ(waitAnswer(master.sendReadMemoryLocation(0x3F, true)), Answer::of(0x99));
}

TEST_F(MemoryBanksTest, AddMemoryBank)
{
    DataLinkLayer::Loop otherDll;
    Slave slave(otherDll);
    MemoryBanks::Bank1 a, b;
    EXPECT_TRUE(slave.addMemoryBank(a));
    EXPECT_FALSE(slave.addMemoryBank(b)); // number exists
    EXPECT_EQ(slave.memoryBank(1), &a);
    EXPECT_NE(slave.memoryBank(0), nullptr);
    EXPECT_EQ(slave.memoryBank(2), nullptr);
}

TEST(StorageRecord, Crc32)
{
    const uint8_t data[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    EXPECT_EQ(Storage::Base::crc32(data, sizeof(data)), 0xCBF43926u); // standard check value
}

TEST(StorageRecord, VersionMismatch)
{
    Storage::Ram storage;
    const uint8_t data[3] = {1, 2, 3};
    uint8_t out[3];
    ASSERT_TRUE(storage.save("k", 1, data, 3));
    EXPECT_TRUE(storage.load("k", 1, out, 3));
    EXPECT_FALSE(storage.load("k", 2, out, 3));
    EXPECT_FALSE(storage.load("k", 1, out, 2));
    EXPECT_FALSE(storage.load("x", 1, out, 3));
}
