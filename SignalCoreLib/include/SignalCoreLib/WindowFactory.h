#pragma once

#include "SignalCoreLib/Export.h"
#include "SignalCoreLib/IWindow.h"

#include <memory>
#include <string>
#include <utility>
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
    // 注册一个窗函数工厂。description 是给用户看的说明文字（UTF-8），界面列出窗函数时直接显示它。
    // 工厂为空或名称已被注册（同名不覆盖）都返回 false
    static bool registerFactory(const std::string& name, std::unique_ptr<IWindowFactory> factory,
                                const std::string& description);

    // 名称不存在时返回 nullptr
    static std::unique_ptr<IWindow> create(const std::string& name);

    // 已注册的全部名称，按注册先后排序
    static std::vector<std::string> names();

    // 已注册的全部窗函数，每项是（注册名，说明文字），按注册先后排序
    static std::vector<std::pair<std::string, std::string>> entries();

private:
    // 注册表：名称 -> 工厂
    static std::unordered_map<std::string, std::unique_ptr<IWindowFactory>>& registry();
};

} // namespace SignalCoreLib
