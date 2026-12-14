#include "DaliBus.h"
#include "Dali/DataLinkLayer/AnswerCollector.h"

using namespace Dali;

/** Several slaves on one data link layer answer as one bus unit (IEC 62386-101 9.6.2). */
using SharedAnswers = DaliBus;

static Frame backward(uint8_t value)
{
    Frame f;
    f.data = value;
    f.size = 8;
    f.flags = DALI_FRAME_BACKWARD;
    return f;
}

TEST(AnswerCollector, NoAnswer)
{
    DataLinkLayer::AnswerCollector c;
    Frame forward, merged;
    c.begin();
    EXPECT_FALSE(c.end(forward, merged));
}

TEST(AnswerCollector, IdenticalAnswers)
{
    DataLinkLayer::AnswerCollector c;
    Frame forward, merged;
    forward.ref = 42;
    c.begin();
    EXPECT_TRUE(c.collect(backward(0x12)));
    EXPECT_TRUE(c.collect(backward(0x12)));
    ASSERT_TRUE(c.end(forward, merged));
    EXPECT_EQ(merged.data, 0x12u);
    EXPECT_EQ(merged.size, 8);
    EXPECT_EQ(merged.flags, DALI_FRAME_BACKWARD);
    EXPECT_EQ(merged.ref, 42u);
}

TEST(AnswerCollector, DifferentAnswersAreCorrupted)
{
    DataLinkLayer::AnswerCollector c;
    Frame forward, merged;
    c.begin();
    c.collect(backward(0x12));
    c.collect(backward(0x12));
    c.collect(backward(0x13));
    ASSERT_TRUE(c.end(forward, merged));
    EXPECT_TRUE(merged.flags & DALI_FRAME_CORRUPTED);
    EXPECT_TRUE(merged.flags & DALI_FRAME_BACKWARD);
}

TEST(AnswerCollector, OnlyWhileActiveAndOnlyBackwardFrames)
{
    DataLinkLayer::AnswerCollector c;
    EXPECT_FALSE(c.collect(backward(1))); // not started
    c.begin();
    Frame forward;
    forward.flags = DALI_FRAME_FORWARD;
    EXPECT_FALSE(c.collect(forward));
    Frame merged;
    EXPECT_FALSE(c.end(forward, merged));
    EXPECT_FALSE(c.collect(backward(1))); // ended
}

TEST_F(SharedAnswers, IdenticalAnswersGiveOneValidFrame)
{
    addSlave();
    addSlave();
    EXPECT_EQ(query(broadcast(), QUERY_CONTROL_GEAR), Answer::yes());
    EXPECT_EQ(query(broadcast(), QUERY_ACTUAL_LEVEL), Answer::of(254));
}

TEST_F(SharedAnswers, DifferentAnswersCollide)
{
    addSlave();
    programShortAddress(1);
    addSlave();
    EXPECT_EQ(query(broadcast(), QUERY_STATUS), Answer::collision()); // short address missing only in one
}

TEST_F(SharedAnswers, NoIsNotContent)
{
    addSlave();
    programShortAddress(1);
    addSlave();
    // only the slave without short address answers YES, the other one answers NO
    EXPECT_EQ(query(broadcast(), QUERY_MISSING_SHORT), Answer::yes());
}

TEST_F(SharedAnswers, OneBackwardFramePerQuery)
{
    addSlave();
    addSlave();
    addSlave();
    dll.clearLog();
    query(broadcast(), QUERY_CONTROL_GEAR);
    int backwardFrames = 0;
    for (const Frame &f : dll.log())
        if (f.flags & DALI_FRAME_BACKWARD) backwardFrames++;
    EXPECT_EQ(backwardFrames, 1);
}
