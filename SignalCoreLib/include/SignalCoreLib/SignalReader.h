#pragma once

#include "SignalCoreLib/Export.h"
#include "SignalCoreLib/SignalData.h"

#include <string>
#include <optional>
#include <cstddef>

namespace SignalCoreLib {

// 失败原因写在 error 里。这些文本是英文的固定措辞，上层（ScanTask）靠匹配
// 其中的关键字来区分失败原因，改措辞时要同步
struct ReadResult {
    bool ok = false;
    std::string error;
    std::size_t skippedLines = 0; // 被插值填补的坏行数
    SignalData data;
};

struct ProbeResult {
    bool ok = false;
    std::string error; // 失败原因，措辞和 ReadResult::error 一致
};

// txt 格式：首行是元数据，如 "fs=2560,N=4096"（逗号或空格分隔），第二行起每行一个 double
// 缺 fs 或没有数据行算无效；坏行（解析失败或是 nan/inf）用前后有效样本线性插值填补
class SIGNALCORELIB_API SignalReader {
public:
    // 读取并解析整个文件。path 按本地编码传入，Windows 下中文路径才能打开
    static ReadResult readFile(const std::string& path);

    // 解析内存里的文本，格式同上
    static ReadResult parse(const std::string& text);

    // 轻量校验：只看有没有 fs 和至少一行数据，不解析数值，用于导入时快速筛选
    static ProbeResult probeFile(const std::string& path);
    // 同上，输入是内存里的文本
    static ProbeResult probe(const std::string& text);
};

} // namespace SignalCoreLib
