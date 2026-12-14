#pragma once
#include <deque>
#include <functional>
#include <initializer_list>
#include <memory>
#include <ostream>

#include <gtest/gtest.h>

#include "Dali/Commands.h"
#include "Dali/DataLinkLayer/Loop.h"
#include "Dali/Master.h"
#include "Dali/Slave.h"
#include "HostPlatform.h"

/** Address of a forward frame as the master builds it: 6 address bits + group/special bit. */
struct Addr
{
    uint8_t value;
    bool group;
};
inline Addr shortAddr(uint8_t address) { return {address, false}; }
inline Addr group(uint8_t group) { return {group, true}; }
inline Addr broadcast() { return {0x3F, true}; }   // 1111111S
inline Addr unaddressed() { return {0x3E, true}; } // 1111110S, only slaves without short address

/** Result of a query as the master sees it. */
struct Answer
{
    enum Kind
    {
        None,
        Value,
        Collision
    } kind = None;
    uint8_t value = 0;

    static Answer none() { return {None, 0}; }
    static Answer of(uint8_t value) { return {Value, value}; }
    static Answer collision() { return {Collision, 0}; }
    static Answer yes() { return of(0xFF); }

    bool operator==(const Answer &o) const { return kind == o.kind && (kind != Value || value == o.value); }
};

inline void PrintTo(const Answer &a, std::ostream *os)
{
    switch (a.kind)
    {
        case Answer::None: *os << "no answer"; break;
        case Answer::Collision: *os << "collision"; break;
        case Answer::Value: *os << "0x" << std::hex << (int)a.value << std::dec << " (" << (int)a.value << ")"; break;
    }
}

/**
 * Test fixture: one master and any number of slaves on a DataLinkLayer::Loop.
 * Every helper runs the bus until all frames (and answers) are delivered.
 */
class DaliBus : public ::testing::Test
{
  protected:
    Dali::DataLinkLayer::Loop dll;
    Dali::Master master{dll};
    std::deque<std::unique_ptr<Dali::Slave>> slaves;

    void SetUp() override
    {
        TestClock::set(1000000);
        TestRandom::seed(1);
        master.init();
    }

    /** Creates a slave with the given device types and initialises it (power on). */
    Dali::Slave &addSlave(std::initializer_list<Dali::DeviceTypes::Base *> deviceTypes = {})
    {
        auto slave = std::make_unique<Dali::Slave>(dll);
        for (Dali::DeviceTypes::Base *dt : deviceTypes) slave->addDeviceType(*dt);
        slave->init();
        slaves.push_back(std::move(slave));
        return *slaves.back();
    }

    /** Creates a slave, calls setup (busUnit, addMemoryBank, storage, ...) and initialises it. */
    Dali::Slave &addSlaveWith(std::function<void(Dali::Slave &)> setup)
    {
        auto slave = std::make_unique<Dali::Slave>(dll);
        setup(*slave);
        slave->init();
        slaves.push_back(std::move(slave));
        return *slaves.back();
    }

    void run()
    {
        dll.process();
        master.process();
    }

    Answer waitAnswer(uint32_t ref)
    {
        run();
        Dali::Response r = master.getResponse(ref);
        if (r.state == Dali::ResponseState::SENT)
        {
            // let the response timeout of the master (50 ms) expire
            TestClock::advance(60000);
            master.process();
            r = master.getResponse(ref);
        }

        if (r.state == Dali::ResponseState::RECEIVED)
        {
            if (r.frame.flags & DALI_FRAME_ERROR) return Answer::collision();
            return Answer::of(r.frame.data & 0xFF);
        }
        return Answer::none();
    }

    Answer query(Addr a, uint8_t command)
    {
        return waitAnswer(master.sendCommand(a.value, command, a.group, true));
    }

    Answer queryExtended(Addr a, uint8_t deviceType, uint8_t command)
    {
        return waitAnswer(master.sendExtendedCommand(a.value, deviceType, command, a.group, true));
    }

    /** Command; config commands (32-129) are sent twice by the master. */
    void command(Addr a, uint8_t command)
    {
        master.sendCommand(a.value, command, a.group, false);
        run();
    }

    /** Direct arc power control. */
    void arc(Addr a, uint8_t level)
    {
        master.sendArc(a.value, level, a.group);
        run();
    }

    void setDtr0(uint8_t value)
    {
        master.sendSpecialCommand(Dali::SpecialCommand::SET_DTR, value);
        run();
    }
    void setDtr1(uint8_t value)
    {
        master.sendSpecialCommand(Dali::SpecialCommand::SET_DTR1, value);
        run();
    }
    void setDtr2(uint8_t value)
    {
        master.sendSpecialCommand(Dali::SpecialCommand::SET_DTR2, value);
        run();
    }

    /** Special command; INITIALISE and RANDOMISE are sent twice by the master. */
    void special(uint8_t command, uint8_t data = 0x00)
    {
        master.sendSpecialCommand(command, data, false);
        run();
    }

    Answer querySpecial(uint8_t command, uint8_t data = 0x00)
    {
        return waitAnswer(master.sendSpecialCommand(command, data, true));
    }

    /** One single special command frame, without the repetition of INITIALISE / RANDOMISE. */
    void specialOnce(uint8_t command, uint8_t data = 0x00)
    {
        Dali::Frame frame;
        frame.size = 16;
        frame.flags = DALI_FRAME_FORWARD;
        frame.data = master.prepareCommand16(true, command, true, data);
        master.sendRaw(frame);
        run();
    }

    void enableDeviceType(uint8_t deviceType)
    {
        master.sendSpecialCommand(Dali::SpecialCommand::ENABLE_DT, deviceType);
        run();
    }

    Dali::Frame forwardFrame(Addr a, uint8_t command)
    {
        Dali::Frame frame;
        frame.size = 16;
        frame.flags = DALI_FRAME_FORWARD;
        frame.data = master.prepareCommand16(a.group, a.value, true, command);
        return frame;
    }

    /** One single frame, without the automatic repetition of config commands. */
    void sendOnce(Addr a, uint8_t command)
    {
        master.sendRaw(forwardFrame(a, command));
        run();
    }

    /** Application extended config command via the master: ENABLE DEVICE TYPE, cmd, cmd. */
    void extendedConfig(Addr a, uint8_t deviceType, uint8_t command)
    {
        master.sendExtendedCommand(a.value, deviceType, command, a.group, false, true);
        run();
    }

    /** A 24 bit forward frame (control device), not accepted by control gear. */
    void send24BitFrame()
    {
        Dali::Frame frame;
        frame.size = 24;
        frame.flags = DALI_FRAME_FORWARD;
        frame.data = 0xFFFE00;
        master.sendRaw(frame);
        run();
    }

    /** Gives all slaves without short address the address (only useful with one such slave). */
    void programShortAddress(uint8_t address)
    {
        setDtr0((address << 1) | 1);
        command(unaddressed(), Dali::DTR_AS_SHORT);
    }
};
