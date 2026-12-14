#pragma once
#include "Dali/Platform.h"
#include "Commands.h"
#include "Dali/Frame.h"
#include "Dali/DataLinkLayer/Base.h"
#if defined(DALI_ARCH_ESP32)
  #include "freertos/FreeRTOS.h"
  #include "freertos/semphr.h"
#elif defined(DALI_ARCH_RP2040)
  #include "pico/mutex.h"
#elif defined(DALI_ARCH_HOST)
  #include <mutex>
#endif

namespace Dali
{
    enum class ResponseState
    {
        NOT_REGISTERED,
        WAITING,
        SENT,
        RECEIVED,
        NO_ANSWER
    };

    struct Response
    {
        uint32_t sent = 0;
        uint32_t ref = 0;
        Frame frame;
        ResponseState state = ResponseState::WAITING;
    };


    class Master
    {
        DataLinkLayer::Base &_dll;
        std::vector<Response> _responses;
        #if defined(DALI_ARCH_ESP32)
            SemaphoreHandle_t _mutex;
        #elif defined(DALI_ARCH_RP2040)
            mutex_t _mutex;
        #elif defined(DALI_ARCH_HOST)
            std::mutex _mutex;
        #endif
        void lock();
        void unlock();
        void receivedFrame(Frame frame);
        /** Sends a command frame, optionally twice (ref of the second frame = ref + 1). Returns ref. */
        uint32_t sendCommandFrame(uint8_t address, uint8_t command, bool isGroup, bool response, bool twice);
        /** Index of the response with this ref, RESPONSE_INDEX_NONE if there is none. */
        uint32_t getResponseIndex(uint32_t ref);
        static constexpr uint32_t RESPONSE_INDEX_NONE = UINT32_MAX;
        void removeResponse(uint32_t ref);

        public:
            /** The data link layer is not owned by the master. Initialise it before init(), call its process() cyclically (once per bus). */
            explicit Master(DataLinkLayer::Base &dll);
            /** Registers the master with the data link layer. */
            void init();
            /** Handles response timeouts. dll.process() must be called separately (once per bus). */
            void process();

            void registerMonitor(std::function<void(Frame)> callback);

            /** Send an arc command to an evg/group (0-254). */
            void sendArc(uint8_t address, uint8_t value, bool isGroup = false);
            /** Send a command to an evg/group. Returns ref. */
            uint32_t sendCommand(uint8_t address, uint8_t command, bool isGroup = false, bool response = false);
            /** Send a special command to an evg/group. Returns ref. */
            uint32_t sendSpecialCommand(uint8_t command, uint8_t value = 0x00, bool response = false);
            /**
             * Send an application extended command (224-255) with ENABLE DEVICE TYPE before.
             * sendTwice: for extended configuration commands, sent as EDT, cmd, cmd (IEC 62386-209 11.3.4.2).
             * Set DTRs before, a DTR between EDT and the command cancels EDT.
             */
            uint32_t sendExtendedCommand(uint8_t address, uint8_t deviceType, uint8_t command, bool isGroup = false, bool response = false, bool sendTwice = false);
            /**
             * Memory banks (IEC 62386-102 9.10). Reading: selectMemoryLocation(), then sendReadMemoryLocation()
             * once per byte (the gear increments DTR0). Writing: selectMemoryLocation(bank, 0x02),
             * sendEnableWriteMemory(), sendWriteMemoryLocation(0x55) to unlock, then the data (DTR0 continues at 0x03),
             * at last select 0x02 again and write 0xFF to lock. Every other command in between ends the write enable.
             */
            /** DTR1 = bank, DTR0 = location. */
            void selectMemoryLocation(uint8_t bank, uint8_t location);
            /** READ MEMORY LOCATION (DTR1, DTR0). Returns ref, NO = location not implemented. */
            uint32_t sendReadMemoryLocation(uint8_t address, bool isGroup = false);
            /** ENABLE WRITE MEMORY, sent twice. */
            void sendEnableWriteMemory(uint8_t address, bool isGroup = false);
            /** WRITE MEMORY LOCATION (DTR1, DTR0, data), answer = data if written, NO if not. reply = false: - NO REPLY. Returns ref. */
            uint32_t sendWriteMemoryLocation(uint8_t data, bool reply = true);
            /** Send a raw telegram */
            uint32_t sendRaw(Frame frame, bool response = false);

            /** Prepare a command with 16 bits. */
            uint32_t prepareCommand16(bool isGroup, uint8_t address, bool selector, uint8_t command);

            /** Get Response by ref. If it is RECEIVED or NO_ANSWER it will be automaticly deleted. */
            Response getResponse(uint32_t ref);
    };
}; // namespace Dali