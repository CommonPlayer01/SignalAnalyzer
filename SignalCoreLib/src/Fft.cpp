#include "SignalCoreLib/Fft.h"

#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

namespace SignalCoreLib {

namespace {
constexpr double kPi = 3.14159265358979323846;
} // namespace

// 2 的幂只有最高位是 1，所以 n & (n-1) 一定为 0
bool Fft::isPowerOfTwo(std::size_t n) {
    return n > 0 && (n & (n - 1)) == 0;
}

// 迭代版的 Cooley-Tukey：先把下标按位反转重排，再从短到长逐级做蝶形合并。
// 要求 n 是 2 的幂，不满足就抛异常：位反转和蝶形都按 2 的幂算下标，硬算下去会越界写内存。
// 逆变换只是旋转因子取共轭，最后再统一除以 N
void Fft::transform(std::vector<Complex>& a, bool inverse) {
    const std::size_t n = a.size();
    // 空序列和单点序列的变换就是它自己
    if (n <= 1) {
        return;
    }
    if (!isPowerOfTwo(n)) {
        throw std::invalid_argument("Fft: point count must be a power of two, got " + std::to_string(n));
    }

    // 位反转置换：把 a[i] 换到下标为 i 的位反转数的位置上
    // j 是位反转后的计数器，每轮加 1：从最高位起把连续的 1 清零，再把遇到的第一个 0 置 1
    for (std::size_t i = 1, j = 0; i < n; ++i) {
        std::size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            std::swap(a[i], a[j]);
        }
    }

    // 蝶形运算：每一级把长度为 len 的段的前后两半合并。
    // wlen 是这一级的旋转因子，w 从 1 开始逐点乘 wlen，得到它的各次幂
    for (std::size_t len = 2; len <= n; len <<= 1) {
        const double angle = (inverse ? 1.0 : -1.0) * 2.0 * kPi / static_cast<double>(len);
        const Complex wlen(std::cos(angle), std::sin(angle));
        for (std::size_t i = 0; i < n; i += len) {
            Complex w(1.0, 0.0);
            for (std::size_t j = 0; j < len / 2; ++j) {
                const Complex u = a[i + j];
                const Complex v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wlen;
            }
        }
    }

    // 逆变换除以 N，和 forward 配对后能还原原序列
    if (inverse) {
        for (auto& x : a) {
            x /= static_cast<double>(n);
        }
    }
}

void Fft::forward(std::vector<Complex>& a) {
    transform(a, false);
}

void Fft::inverse(std::vector<Complex>& a) {
    transform(a, true);
}

} // namespace SignalCoreLib
