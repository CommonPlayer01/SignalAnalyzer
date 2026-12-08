#include "SignalCoreLib/WindowFactory.h"
#include "SignalCoreLib/IWindow.h"

namespace SignalCoreLib {

namespace {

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

std::unordered_map<std::string, std::unique_ptr<IWindowFactory>>& WindowFactory::registry() {
    static std::unordered_map<std::string, std::unique_ptr<IWindowFactory>> reg;
    return reg;
}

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