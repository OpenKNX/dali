#include "Master.h"

namespace Dali
{
    Master::Master(DataLinkLayer::Base &dll) : _dll(dll)
    {
    #if defined(DALI_ARCH_ESP32)
        _mutex = xSemaphoreCreateMutex();
    #elif defined(DALI_ARCH_RP2040)
        mutex_init(&_mutex);
    #endif
    }

    void Master::lock() {
    #if defined(DALI_ARCH_ESP32)
        xSemaphoreTake(_mutex, portMAX_DELAY);
    #elif defined(DALI_ARCH_RP2040)
        mutex_enter_blocking(&_mutex);
    #elif defined(DALI_ARCH_HOST)
        _mutex.lock();
    #endif
    }

    void Master::unlock() {
    #if defined(DALI_ARCH_ESP32)
        xSemaphoreGive(_mutex);
    #elif defined(DALI_ARCH_RP2040)
        mutex_exit(&_mutex);
    #elif defined(DALI_ARCH_HOST)
        _mutex.unlock();
    #endif
    }

    void Master::init()
    {
        lock();
        _dll.registerMonitor([this](Frame frame) { this->receivedFrame(frame); });
        unlock();
    }

    void Master::process()
    {
        lock();

        // Index-Schleife statt range-for: erase() während range-for macht den Iterator ungültig
        for(size_t i = 0; i < _responses.size();)
        {
            Response &r = _responses[i];

            if(r.state == ResponseState::SENT && ((micros() - r.sent) > 50000))
            {
                r.state = ResponseState::NO_ANSWER;
            }

            if((r.state == ResponseState::NO_ANSWER || r.state == ResponseState::RECEIVED)
                 && ((micros() - r.sent) > 100000))
            {
                // We got a response but no one cares...
                // printf("Response %u not handled\n", r.ref);
                _responses.erase(_responses.begin() + i);
                continue;
            }

            if(r.state == ResponseState::WAITING && ((micros() - r.ref) > 10000000))
            {
                // It seems we did not send it...
                // TODO handle it
                DALI_LOGW("Frame not sent %lu - %lu (%lu)", (unsigned long)r.ref, (unsigned long)micros(), (unsigned long)(micros() - r.ref));
                _responses.erase(_responses.begin() + i);
                continue;
            }

            i++;
        }
        unlock();
    }

    void Master::removeResponse(uint32_t ref)
    {
        uint32_t index = getResponseIndex(ref);
        if(index != RESPONSE_INDEX_NONE)
        {
            _responses.erase(_responses.begin() + index);
        }
    }

    uint32_t Master::getResponseIndex(uint32_t ref)
    {
        for(size_t i = 0; i < _responses.size(); i++)
        {
            if(_responses[i].ref == ref)
            {
                return i;
            }
        }

        return RESPONSE_INDEX_NONE;
    }

    Response Master::getResponse(uint32_t ref)
    {
        lock();
        for(auto &r : _responses)
        {
            if(r.ref == ref)
            {
                // Kopie vor dem Entfernen, sonst zeigt r auf das nachgerückte Element
                Response copy = r;
                if(copy.state == ResponseState::RECEIVED || copy.state == ResponseState::NO_ANSWER)
                    removeResponse(ref);
                unlock();
                return copy;
            }
        }

        Response r;
        r.state = ResponseState::NOT_REGISTERED;
        unlock();
        return r;
    }

    void Master::registerMonitor(std::function<void(Frame)> callback)
    {
        lock();
        _dll.registerMonitor(callback);
        unlock();
    }

    void Master::receivedFrame(Frame frame)
    {
        // called from dll.process(), which is no longer run with the lock held
        lock();
        for(Response &r : _responses)
        {
            if(r.ref == frame.ref)
            {
                if(frame.flags & DALI_FRAME_BACKWARD)
                {
                    r.frame = frame;
                    r.state = ResponseState::RECEIVED;
                }
                else
                {
                    r.state = ResponseState::SENT;
                    r.sent = frame.timestamp;
                }
            }
        }
        unlock();
    }

    void Master::sendArc(uint8_t address, uint8_t value, bool isGroup)
    {
        lock();
        Frame frame;
        frame.data = prepareCommand16(isGroup, address, false, value);
        frame.flags = DALI_FRAME_FORWARD;
        frame.size = 16;
        _dll.transmitFrame(frame);
        unlock();
    }

    uint32_t Master::sendCommand(uint8_t address, uint8_t command, bool isGroup, bool response)
    {
        // configuration commands 32-129 are sent twice
        return sendCommandFrame(address, command, isGroup, response, command >= 32 && command <= 129);
    }

    uint32_t Master::sendCommandFrame(uint8_t address, uint8_t command, bool isGroup, bool response, bool twice)
    {
        lock();
        Frame frame;
        frame.data = prepareCommand16(isGroup, address, true, command);
        frame.flags = DALI_FRAME_FORWARD;
        frame.size = 16;
        frame.ref = micros();

        if(twice)
        {
            _dll.transmitFrame(frame);
            frame.ref += 1;
        }

        if(response)
        {
            Response r;
            r.ref = frame.ref;
            _responses.push_back(r);
        }

        _dll.transmitFrame(frame);
        unlock();
        return frame.ref;
    }

    uint32_t Master::sendSpecialCommand(uint8_t command, uint8_t value, bool response)
    {
        lock();
        Frame frame;
        frame.data = prepareCommand16(true, command, true, value);
        frame.flags = DALI_FRAME_FORWARD;
        frame.size = 16;
        frame.ref = micros();
        
        if(command == SpecialCommand::INITIALISE || command == SpecialCommand::RANDOMISE)
        {
            // This is a configuration command so send it twice
            _dll.transmitFrame(frame);
            frame.ref += 1;
        }

        if(response)
        {
            Response r;
            r.ref = frame.ref;
            _responses.push_back(r);
        }

        _dll.transmitFrame(frame);
        unlock();
        return frame.ref;
    }

    uint32_t Master::sendExtendedCommand(uint8_t address, uint8_t deviceType, uint8_t command, bool isGroup, bool response, bool sendTwice)
    {
        sendSpecialCommand(SpecialCommand::ENABLE_DT, deviceType, false);
        return sendCommandFrame(address, command, isGroup, response, sendTwice);
    }

    void Master::selectMemoryLocation(uint8_t bank, uint8_t location)
    {
        sendSpecialCommand(SpecialCommand::SET_DTR1, bank);
        sendSpecialCommand(SpecialCommand::SET_DTR, location);
    }

    uint32_t Master::sendReadMemoryLocation(uint8_t address, bool isGroup)
    {
        return sendCommand(address, Command::READ_MEMORY_LOCATION, isGroup, true);
    }

    void Master::sendEnableWriteMemory(uint8_t address, bool isGroup)
    {
        sendCommand(address, Command::ENABLE_WRITE_MEMORY, isGroup, false); // config command: sent twice
    }

    uint32_t Master::sendWriteMemoryLocation(uint8_t data, bool reply)
    {
        if (reply) return sendSpecialCommand(SpecialCommand::WRITE_MEMORY_LOCATION, data, true);
        return sendSpecialCommand(SpecialCommand::WRITE_MEMORY_LOCATION_NOREPLY, data, false);
    }

    uint32_t Master::sendRaw(Frame frame, bool response)
    {
        lock();
        frame.ref = micros();
        if(response)
        {
            Response r;
            r.ref = frame.ref;
            _responses.push_back(r);
        }
        _dll.transmitFrame(frame);
        unlock();
        return frame.ref;
    }

    uint32_t Master::prepareCommand16(bool isGroup, uint8_t byte0, bool selector, uint8_t byte1)
    {
        uint32_t data = 0;
        data |= (isGroup ? 1 : 0) << 15;
        data |= (byte0 & 0x3F) << 9;
        data |= (selector ? 1 : 0) << 8;
        data |= (byte1 & 0xFF);
        return data;
    }
};