#pragma once

#include "SignalCoreLib/Export.h"
#include "SignalCoreLib/IWindow.h"

#include <memory>
#include <string>
#include <vector>
#include <unordered_map>

namespace SignalCoreLib {

// 窗函数的工厂接口，新增窗函数时实现它并调用 WindowFactory::registerFactory 注册
class IWindowFactory {
public:
    virtual ~IWindowFactory() = default;

    virtual std::unique_ptr<IWindow> createWindow() const = 0;
};

// 按名称创建窗函数，内置窗在 WindowFactory.cpp 里注册
class SIGNALCORELIB_API WindowFactory {
public:
    // 同名重复注册返回 false
    static bool registerFactory(const std::string& name, std::unique_ptr<IWindowFactory> factory);

    // 名称不存在时返回 nullptr
    static std::unique_ptr<IWindow> create(const std::string& name);

    // 已注册的全部名称，顺序不固定
    static std::vector<std::string> names();

private:
    static std::unordered_map<std::string, std::unique_ptr<IWindowFactory>>& registry();
};

} // namespace SignalCoreLib
