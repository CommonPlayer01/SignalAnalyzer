#include "SignalCoreLib/WindowFactory.h"
#include "SignalCoreLib/IWindow.h"

namespace SignalCoreLib {

namespace {

// 每种内置窗对应一个工厂
class RectWindowFactory : public IWindowFactory {
public:
    std::unique_ptr<IWindow> createWindow() const override {
        return std::make_unique<RectWindow>();
    }
};

class HannWindowFactory : public IWindowFactory {
public:
    std::unique_ptr<IWindow> createWindow() const override {
        return std::make_unique<HannWindow>();
    }
};
} // namespace

// 注册表是函数内的静态对象，第一次调用时才构造，
// 不受各编译单元之间静态初始化先后顺序的影响
std::unordered_map<std::string, std::unique_ptr<IWindowFactory>>& WindowFactory::registry() {
    static std::unordered_map<std::string, std::unique_ptr<IWindowFactory>> reg;
    return reg;
}

// 工厂为空或名称已被占用都返回 false，注册表保持不变
bool WindowFactory::registerFactory(const std::string& name, std::unique_ptr<IWindowFactory> factory) {
    if (!factory) {
        return false;
    }
    auto& reg = registry();
    if (reg.find(name) != reg.end()) {
        return false;
    }
    reg[name] = std::move(factory);
    return true;
}

std::unique_ptr<IWindow> WindowFactory::create(const std::string& name) {
    auto& reg = registry();
    const auto it = reg.find(name);
    if (it == reg.end()) {
        return nullptr;
    }
    return it->second->createWindow();
}

// 顺序取决于 unordered_map，不保证稳定
std::vector<std::string> WindowFactory::names() {
    std::vector<std::string> result;
    const auto& reg = registry();
    result.reserve(reg.size());
    for (const auto& kv : reg) {
        result.push_back(kv.first);
    }
    return result;
}

namespace {

// 静态对象在 main 之前构造，顺便把内置窗注册进去；新增窗函数在这里加一行
struct BuiltinWindowRegistrar {
    BuiltinWindowRegistrar() {
        WindowFactory::registerFactory("rect", std::make_unique<RectWindowFactory>());
        WindowFactory::registerFactory("hann", std::make_unique<HannWindowFactory>());
    }
};

const BuiltinWindowRegistrar g_builtinWindowRegistrar;
} // namespace

} // namespace SignalCoreLib