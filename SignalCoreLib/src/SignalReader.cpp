#include "SignalCoreLib/SignalReader.h"

#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <cstdlib>
#include <cmath>

namespace SignalCoreLib {

namespace {

std::string trim(const std::string& s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return "";
    }
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

// 从首行元数据里取 fs，逗号或空格分隔都认，如 "fs=2560,N=4096"
std::optional<double> parseSampleRate(const std::string& line) {
    std::stringstream ss(line);
    std::string segment;
    while (std::getline(ss, segment, ',')) {
        const std::string seg = trim(segment);
        if (seg.empty()) {
            continue;
        }
        std::stringstream segss(seg);
        std::string token;
        while (segss >> token) {
            const auto eq = token.find('=');
            if (eq == std::string::npos) {
                continue;
            }
            const std::string key = trim(token.substr(0, eq));
            const std::string val = trim(token.substr(eq + 1));
            if (key == "fs") {
                char* end = nullptr;
                const double v = std::strtod(val.c_str(), &end);
                if (end != val.c_str() && *end == '\0') {
                    return v;
                }
                return std::nullopt;
            }
        }
    }
    return std::nullopt;
}
} // namespace

ReadResult SignalReader::parse(const std::string& text) {
    ReadResult result;
    std::stringstream ss(text);
    std::string line;
    if (!std::getline(ss, line)) {
        result.error = "empty file";
        return result;
    }
    const auto fs = parseSampleRate(line);
    if (!fs.has_value()) {
        result.error = "missing or invalid fs metadata";
        return result;
    }
    struct Sample { std::size_t index; double value; };
    std::vector<Sample> valid;
    std::size_t rowCount = 0;
    std::size_t skipped = 0;

    // 空行直接跳过；坏行（解析失败或非有限值）只占位置，稍后插值
    while (std::getline(ss, line)) {
        const std::string t = trim(line);
        if (t.empty()) {
            continue;
        }
        char* end = nullptr;
        const double v = std::strtod(t.c_str(), &end);
        if (end == t.c_str() || *end != '\0' || !std::isfinite(v)) {
            ++skipped;
        } else {
            valid.push_back(Sample{rowCount, v});
        }
        ++rowCount;
    }

    if (valid.empty()) {
        result.error = "no valid data rows";
        return result;
    }

    std::vector<double> samples(rowCount, 0.0);
    // 有效样本放回原位置，首尾的坏行取最近的 valid 值，中间的线性插值
    for (const Sample& s : valid) {
        samples[s.index] = s.value;
    }
    for (std::size_t i = 0; i < valid.front().index; ++i) {
        samples[i] = valid.front().value;
    }
    for (std::size_t i = valid.back().index + 1; i < rowCount; ++i) {
        samples[i] = valid.back().value;
    }
    for (std::size_t k = 0; k + 1 < valid.size(); ++k) {
        const Sample& a = valid[k];
        const Sample& b = valid[k + 1];
        const std::size_t span = b.index - a.index;
        for (std::size_t p = a.index + 1; p < b.index; ++p) {
            const double t = static_cast<double>(p - a.index) / static_cast<double>(span);
            samples[p] = a.value + (b.value - a.value) * t;
        }
    }

    result.ok = true;
    result.skippedLines = skipped;
    result.data = SignalData(fs.value(), std::move(samples));
    return result;
}

ReadResult SignalReader::readFile(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        ReadResult result;
        result.error = "cannot open file: " + path;
        return result;
    }
    std::stringstream ss;
    ss << in.rdbuf();
    return parse(ss.str());
}

ProbeResult SignalReader::probe(const std::string& text) {
    ProbeResult result;
    std::stringstream ss(text);
    std::string line;

    if (!std::getline(ss, line)) {
        result.error = "empty file";
        return result;
    }
    if (!parseSampleRate(line).has_value()) {
        result.error = "missing or invalid fs metadata";
        return result;
    }
    while (std::getline(ss, line)) {
        if (!trim(line).empty()) {
            result.ok = true;
            return result;
        }
    }
    result.error = "no valid data rows";
    return result;
}

ProbeResult SignalReader::probeFile(const std::string& path) {
    ProbeResult result;
    std::ifstream in(path);
    if (!in.is_open()) {
        result.error = "cannot open file: " + path;
        return result;
    }
    std::string line;
    if (!std::getline(in, line)) {
        result.error = "empty file";
        return result;
    }
    if (!parseSampleRate(line).has_value()) {
        result.error = "missing or invalid fs metadata";
        return result;
    }
    while (std::getline(in, line)) {
        if (!trim(line).empty()) {
            result.ok = true;
            return result;
        }
    }
    result.error = "no valid data rows";
    return result;
}

} // namespace SignalCoreLib
