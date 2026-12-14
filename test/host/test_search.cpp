#include <algorithm>
#include <set>
#include <vector>

#include "DaliBus.h"

using namespace Dali;

using State = Slave::InitialisationState;

class Search : public DaliBus
{
  protected:
    void setSearchAddress(uint32_t address)
    {
        special(SEARCHADDRH, (address >> 16) & 0xFF);
        special(SEARCHADDRM, (address >> 8) & 0xFF);
        special(SEARCHADDRL, address & 0xFF);
    }

    /** COMPARE: true if at least one slave answered (YES or collision). */
    bool compare()
    {
        return querySpecial(COMPARE).kind != Answer::None;
    }

    /**
     * Binary search as a master does it: finds the lowest random address, programs the next
     * short address and withdraws the slave, until no slave answers COMPARE any more.
     * initialise: data of INITIALISE (0x00 all, 0xFF without short address).
     * Returns the number of programmed slaves.
     */
    int searchAndProgram(uint8_t initialise = 0x00, bool randomise = true, uint8_t firstShortAddress = 0)
    {
        special(INITIALISE, initialise);
        if (randomise) special(RANDOMISE);

        uint8_t next = firstShortAddress;
        while (true)
        {
            setSearchAddress(0xFFFFFF);
            if (!compare()) break;

            uint32_t low = 0, high = 0xFFFFFF;
            while (low < high)
            {
                const uint32_t mid = (low + high) / 2;
                setSearchAddress(mid);
                if (compare())
                    high = mid;
                else
                    low = mid + 1;
            }

            setSearchAddress(low);
            special(PROGRAMSHORT, (next << 1) | 1);
            EXPECT_EQ(querySpecial(VERIFYSHORT, (next << 1) | 1), Answer::yes());
            special(WITHDRAW);
            next++;
        }

        special(TERMINATE);
        return next - firstShortAddress;
    }
};

TEST_F(Search, FindsSingleSlave)
{
    Slave &slave = addSlave();
    EXPECT_EQ(searchAndProgram(), 1);
    EXPECT_EQ(slave.shortAddress(), 0);
    EXPECT_EQ(slave.initialisationState(), State::Disabled);
    EXPECT_EQ(query(shortAddr(0), QUERY_CONTROL_GEAR), Answer::yes());
}

TEST_F(Search, FindsTenSlavesWithUniqueAddresses)
{
    for (int i = 0; i < 10; i++) addSlave();
    EXPECT_EQ(searchAndProgram(), 10);

    // unique short addresses 0-9, assigned in ascending order of the random address
    std::vector<const Slave *> sorted;
    std::set<uint8_t> addresses;
    for (auto &s : slaves)
    {
        sorted.push_back(s.get());
        addresses.insert(s->shortAddress());
    }
    EXPECT_EQ(addresses.size(), 10u);
    std::sort(sorted.begin(), sorted.end(), [](const Slave *a, const Slave *b) { return a->longAddress() < b->longAddress(); });
    for (size_t i = 0; i < sorted.size(); i++) EXPECT_EQ(sorted[i]->shortAddress(), i);

    for (uint8_t a = 0; a < 10; a++) EXPECT_EQ(query(shortAddr(a), QUERY_CONTROL_GEAR), Answer::yes()) << "short address " << (int)a;
    EXPECT_EQ(query(shortAddr(10), QUERY_CONTROL_GEAR), Answer::none());
}

TEST_F(Search, OnlyNewSlavesWithInitialiseUnaddressed)
{
    Slave &existing = addSlave();
    programShortAddress(0);
    Slave &a = addSlave();
    Slave &b = addSlave();

    EXPECT_EQ(searchAndProgram(0xFF, true, 1), 2);
    EXPECT_EQ(existing.shortAddress(), 0);
    std::set<uint8_t> newAddresses = {a.shortAddress(), b.shortAddress()};
    EXPECT_EQ(newAddresses, (std::set<uint8_t>{1, 2}));
}

TEST_F(Search, CommandsIgnoredWithoutInitialise)
{
    Slave &slave = addSlave();
    setSearchAddress(0xFFFFFF);
    EXPECT_FALSE(compare());

    setSearchAddress(slave.longAddress());
    special(PROGRAMSHORT, (5 << 1) | 1);
    EXPECT_EQ(slave.shortAddress(), Slave::DALI_SHORT_ADDRESS_NONE);
    EXPECT_EQ(slave.searchAddress(), 0xFFFFFFu); // SEARCHADDR ignored as well
}

TEST_F(Search, InitialiseSentOnceIsIgnored)
{
    Slave &slave = addSlave();
    specialOnce(INITIALISE, 0x00);
    EXPECT_EQ(slave.initialisationState(), State::Disabled);
    special(INITIALISE, 0x00);
    EXPECT_EQ(slave.initialisationState(), State::Enabled);
}

TEST_F(Search, InitialiseSelection)
{
    Slave &addressed = addSlave();
    programShortAddress(7);
    Slave &unaddressed = addSlave();

    special(INITIALISE, 0xFF); // only without short address
    EXPECT_EQ(addressed.initialisationState(), State::Disabled);
    EXPECT_EQ(unaddressed.initialisationState(), State::Enabled);
    special(TERMINATE);

    special(INITIALISE, (7 << 1) | 1); // only short address 7
    EXPECT_EQ(addressed.initialisationState(), State::Enabled);
    EXPECT_EQ(unaddressed.initialisationState(), State::Disabled);
    special(TERMINATE);

    special(INITIALISE, 0x00); // all
    EXPECT_EQ(addressed.initialisationState(), State::Enabled);
    EXPECT_EQ(unaddressed.initialisationState(), State::Enabled);
}

TEST_F(Search, RandomiseNeedsInitialiseAndSendTwice)
{
    Slave &slave = addSlave();
    const uint32_t before = slave.longAddress();

    special(RANDOMISE);
    EXPECT_EQ(slave.longAddress(), before); // not in initialisation state

    special(INITIALISE, 0x00);
    specialOnce(RANDOMISE);
    EXPECT_EQ(slave.longAddress(), before); // sent once

    special(RANDOMISE);
    EXPECT_NE(slave.longAddress(), before);
}

TEST_F(Search, CompareAndWithdraw)
{
    Slave &slave = addSlave();
    special(INITIALISE, 0x00);
    const uint32_t random = slave.longAddress();

    setSearchAddress(random);
    EXPECT_TRUE(compare());
    setSearchAddress(random - 1);
    EXPECT_FALSE(compare());

    setSearchAddress(random);
    special(WITHDRAW);
    EXPECT_EQ(slave.initialisationState(), State::Withdrawn);
    EXPECT_FALSE(compare()); // withdrawn: no answer any more
}

TEST_F(Search, QueryShortAddress)
{
    Slave &slave = addSlave();
    special(INITIALISE, 0x00);
    setSearchAddress(slave.longAddress());
    EXPECT_EQ(querySpecial(QUERY_SHORT), Answer::of(0xFF)); // no short address

    special(PROGRAMSHORT, (9 << 1) | 1);
    EXPECT_EQ(querySpecial(QUERY_SHORT), Answer::of((9 << 1) | 1));

    special(PROGRAMSHORT, 0xFF); // delete
    EXPECT_EQ(slave.shortAddress(), Slave::DALI_SHORT_ADDRESS_NONE);

    setSearchAddress(slave.longAddress() ^ 1);
    EXPECT_EQ(querySpecial(QUERY_SHORT), Answer::none()); // other search address
}

TEST_F(Search, WithdrawnStaysWithdrawnOnInitialise)
{
    Slave &slave = addSlave();
    special(INITIALISE, 0x00);
    setSearchAddress(slave.longAddress());
    special(WITHDRAW);

    special(INITIALISE, 0x00);
    EXPECT_EQ(slave.initialisationState(), State::Withdrawn);
    EXPECT_FALSE(compare());
}

TEST_F(Search, ShortAddressCommandsInWithdrawn)
{
    Slave &slave = addSlave();
    special(INITIALISE, 0x00);
    setSearchAddress(slave.longAddress());
    special(WITHDRAW);
    ASSERT_EQ(slave.initialisationState(), State::Withdrawn);

    // PROGRAM and QUERY SHORT ADDRESS: in WITHDRAWN with matching search address
    special(PROGRAMSHORT, (4 << 1) | 1);
    EXPECT_EQ(slave.shortAddress(), 4);
    EXPECT_EQ(querySpecial(QUERY_SHORT), Answer::of((4 << 1) | 1));

    // VERIFY SHORT ADDRESS: without comparing the search address
    setSearchAddress(slave.longAddress() ^ 1);
    EXPECT_EQ(querySpecial(VERIFYSHORT, (4 << 1) | 1), Answer::yes());
    EXPECT_EQ(querySpecial(QUERY_SHORT), Answer::none());
    special(PROGRAMSHORT, (5 << 1) | 1);
    EXPECT_EQ(slave.shortAddress(), 4);
}

TEST_F(Search, VerifyIgnoredWhenDisabled)
{
    addSlave();
    programShortAddress(3);
    EXPECT_EQ(querySpecial(VERIFYSHORT, (3 << 1) | 1), Answer::none());
}

TEST_F(Search, InitialiseNotSelectedDoesNotRestartTimer)
{
    Slave &slave = addSlave();
    special(INITIALISE, 0x00);
    TestClock::advance(10 * 60 * 1000000UL);
    special(INITIALISE, (7 << 1) | 1); // short address 7: not this slave
    TestClock::advance(6 * 60 * 1000000UL);
    slave.process();
    EXPECT_EQ(slave.initialisationState(), State::Disabled);
}

TEST_F(Search, InitialiseSelectedRestartsTimer)
{
    Slave &slave = addSlave();
    special(INITIALISE, 0x00);
    TestClock::advance(10 * 60 * 1000000UL);
    special(INITIALISE, 0x00);
    TestClock::advance(6 * 60 * 1000000UL);
    slave.process();
    EXPECT_EQ(slave.initialisationState(), State::Enabled);
}

TEST_F(Search, InitialisationEndsAfter15Minutes)
{
    Slave &slave = addSlave();
    special(INITIALISE, 0x00);
    TestClock::advance(14 * 60 * 1000000UL);
    slave.process();
    EXPECT_EQ(slave.initialisationState(), State::Enabled);

    TestClock::advance(2 * 60 * 1000000UL);
    slave.process();
    EXPECT_EQ(slave.initialisationState(), State::Disabled);
}
