#include "SignalCoreLib/SignalReader.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <string>

using namespace SignalCoreLib;

// 坏行在 2.0 和 4.0 之间，按等间隔插值成 3.0；样本数是 4 而不是 3
TEST(SignalReaderTest, BadLineIsInterpolated) {
    const ReadResult result = SignalReader::parse("fs=2560,N=4096\n1.0\n2.0\nbad-line\n4.0\n");
    ASSERT_TRUE(result.ok) << result.error;
    EXPECT_EQ(result.data.size(), 4u);
    EXPECT_EQ(result.skippedLines, 1u);
    EXPECT_NEAR(result.data.sampleRate(), 2560.0, 1e-9);
    EXPECT_NEAR(result.data.at(2), 3.0, 1e-9);
}

// 数据行中间的空行按坏行处理：占一个位置、计入 skippedLines、按前后样本插值。
// 三个连续空行夹在 0.0 和 4.0 之间，插值成 1.0、2.0、3.0，样本数是 5 而不是 2
TEST(SignalReaderTest, BlankLineBetweenRowsIsInterpolated) {
    const ReadResult result = SignalReader::parse("fs=2560,N=4096\n0.0\n\n\n\n4.0\n");
    ASSERT_TRUE(result.ok) << result.error;
    ASSERT_EQ(result.data.size(), 5u);
    EXPECT_EQ(result.skippedLines, 3u);
    for (std::size_t i = 0; i < 5; ++i)
        EXPECT_NEAR(result.data.at(i), static_cast<double>(i), 1e-9) << "i=" << i;
}

// 首尾的空行（含只有空白的行）只是排版，不占位置也不算坏行
TEST(SignalReaderTest, LeadingAndTrailingBlankLinesAreIgnored) {
    const ReadResult result = SignalReader::parse("fs=2560,N=4096\n\n  \t\n1.0\n2.0\n3.0\n\n\n");
    ASSERT_TRUE(result.ok) << result.error;
    EXPECT_EQ(result.data.size(), 3u);
    EXPECT_EQ(result.skippedLines, 0u);
    EXPECT_NEAR(result.data.at(0), 1.0, 1e-9);
    EXPECT_NEAR(result.data.at(2), 3.0, 1e-9);
}

// 首行没有 fs 不能解析。错误文本里的关键字，上层（ScanTask）靠匹配来区分失败原因，
// 改了措辞这里会失败，提醒两边同步
TEST(SignalReaderTest, MissingFsIsRejected) {
    const ReadResult result = SignalReader::parse("N=4096\n1.0\n2.0\n");
    EXPECT_FALSE(result.ok);
    EXPECT_NE(result.error.find("fs"), std::string::npos);
}

// 首行之后没有数据行：空文件、只有元数据、只有空行，都算无效
TEST(SignalReaderTest, TextWithoutDataRowsIsRejected) {
    EXPECT_FALSE(SignalReader::parse("").ok);
    EXPECT_FALSE(SignalReader::parse("fs=1000,N=4\n").ok);

    const ReadResult blanksOnly = SignalReader::parse("fs=1000,N=4\n\n\n");
    EXPECT_FALSE(blanksOnly.ok);
    EXPECT_NE(blanksOnly.error.find("no valid data rows"), std::string::npos);
}
