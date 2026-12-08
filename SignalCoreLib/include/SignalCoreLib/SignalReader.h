#pragma once

#include "SignalCoreLib/SignalData.h"

#include <string>
#include <optional>
#include <cstddef>

namespace SignalCoreLib {

struct ReadResult {
    bool ok = false;
    std::string error;
    std::size_t skippedLines = 0; // 被插值填补的坏行数
    SignalData data;
};

struct ProbeResult {
    bool ok = false;
    std::string error;
};

// txt 格式：首行是元数据，如 "fs=2560,N=4096"（逗号或空格分隔），第二行起每行一个 double
// 缺 fs 或没有数据行算无效；坏行（解析失败或是 nan/inf）用前后有效样本线性插值填补
class SignalReader {
public:
    static ReadResult readFile(const std::string& path);

    static ReadResult parse(const std::string& text);

    // 轻量校验：只看有没有 fs 和至少一行数据，不解析数值，用于导入时快速筛选
    static ProbeResult probeFile(const std::string& path);
    static ProbeResult probe(const std::string& text);
};

} // namespace SignalCoreLib
