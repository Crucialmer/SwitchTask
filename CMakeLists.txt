cmake_minimum_required(VERSION 3.21)
project(SwitchTask VERSION 4.6.1) # SwitchTask v4.6.1 版本

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
# 不硬编码 Qt 路径，改由命令行 -DCMAKE_PREFIX_PATH= 或环境变量传入
list(APPEND CMAKE_AUTOUIC_SEARCH_PATHS ui) # 如果.ui文件不在.cpp同一目录下，需要添加搜索路径

# 版本信息统一来自 project() 声明（applicationVersion 也由此注入）
set(VERSION_MAJOR ${PROJECT_VERSION_MAJOR})
set(VERSION_MINOR ${PROJECT_VERSION_MINOR})
set(VERSION_PATCH ${PROJECT_VERSION_PATCH})

set(COMPANY_NAME "Crucialmer")
set(FILE_DESCRIPTION "SwitchTask - Window Switcher")
set(PRODUCT_NAME "SwitchTask")
# 设置图标的相对路径
# 图标会被缓存，修改后不生效的话，需要删除AppData\Local\IconCache.db & 重启资源管理器，该文件在PC重启后自动创建
set(ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/img/icon.ico")

set(VERSIONINFO_RC "${CMAKE_CURRENT_BINARY_DIR}/VersionInfo.rc")
# 处理.in模板文件 生成版本信息文件
configure_file(
        VersionInfo.rc.in
        ${VERSIONINFO_RC}
        @ONLY # 只处理@var@格式的变量
)

include_directories(header)

# 最低 6.8：QStyleHints::setColorScheme()/colorSchemeChanged 方可用（Theme.h 依赖；缺失时给出明确的配置期报错）
find_package(Qt6 6.8 COMPONENTS
        Core
        Gui
        Widgets
        Xml
        Network
        REQUIRED)

add_executable(${PROJECT_NAME} src/main.cpp
        ${VERSIONINFO_RC}
        res.qrc
        src/widget.cpp
        header/widget.h
        ui/widget.ui
        src/ThumbnailPreview.cpp
        header/ThumbnailPreview.h
        src/CardBadgeOverlay.cpp
        header/CardBadgeOverlay.h
        src/utils/winEventHook.cpp
        header/utils/winEventHook.h
        src/utils/Util.cpp
        header/utils/Util.h
        header/utils/setWindowBlur.h
        src/utils/setWindowBlur.cpp
        src/utils/IconOnlyDelegate.cpp
        header/utils/IconOnlyDelegate.h
        src/utils/CenteredGridListWidget.cpp
        header/utils/CenteredGridListWidget.h
        header/utils/uiautomation.h
        src/utils/uiautomation.cpp
        src/utils/AppUtil.cpp
        header/utils/AppUtil.h
        src/utils/KeyboardHooker.cpp
        header/utils/KeyboardHooker.h
        src/utils/TaskbarWheelHooker.cpp
        header/utils/TaskbarWheelHooker.h
        src/utils/UpdateChecker.cpp
        header/utils/UpdateChecker.h
        src/utils/QtWin.cpp
        header/utils/QtWin.h
        header/utils/ComInitializer.h
        header/utils/SingleApp.h
        header/utils/Startup.h
        src/utils/SystemTray.cpp
        header/utils/SystemTray.h
        header/utils/ConfigManager.h
        header/utils/ConfigManagerBase.h
        header/utils/CoreLogic.h
        src/utils/Theme.cpp
        header/utils/Theme.h
        header/utils/MacTitleBar.h
        header/utils/MacControls.h
        header/utils/MacToast.h
        src/utils/MacToast.cpp
        header/SettingsDialog.h
        src/SettingsDialog.cpp
        src/UpdateDialog.cpp
        header/UpdateDialog.h
        ui/UpdateDialog.ui)
target_link_libraries(${PROJECT_NAME}
        Qt::Core
        Qt::Gui
        Qt::Widgets
        Qt::Xml
        Qt::Network
        Qt::CorePrivate   # UpdateDialog.cpp 使用了 QtCore/private/qzipreader_p.h
        Qt::GuiPrivate    # 引用 Qt6Gui_PRIVATE_INCLUDE_DIRS
        Dwmapi
        Propsys          # AppUtil.cpp 使用 propsys (SHGetPropertyStoreFromParsingName)
        Comctl32         # commoncontrols.h

)

# 启用`gui_private`模块
# 必须放在find_package之后，否则`Qt6Gui_PRIVATE_INCLUDE_DIRS`变量未定义
target_include_directories(${PROJECT_NAME} PRIVATE ${Qt6Gui_PRIVATE_INCLUDE_DIRS})

set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME "SwitchTask") # 设置输出文件名
# 用生成器表达式兼容多配置生成器（Visual Studio 下 CMAKE_BUILD_TYPE 为空）
set_target_properties(${PROJECT_NAME} PROPERTIES WIN32_EXECUTABLE $<CONFIG:Release>)

target_compile_definitions(${PROJECT_NAME} PRIVATE
        APP_VERSION="${PROJECT_VERSION}" # 注入 QApplication::applicationVersion()（UpdateDialog 更新检查依赖）
        QT_DEPRECATED_WARNINGS
        UNICODE # for Windows API，使用W版本
        _UNICODE # for C/C++ 标准库
)
# Release 关闭 qDebug 输出（qInfo/qWarning 保留）：每次弹窗几十条 OutputDebugString，挂调试器时是真延迟
target_compile_definitions(${PROJECT_NAME} PRIVATE $<$<CONFIG:Release>:QT_NO_DEBUG_OUTPUT>)

if (MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE
            /utf-8
            /W4            # 开启高等级警告
            /permissive-   # 标准一致性
            /GS            # 栈缓冲区安全检查 (Buffer Security Check)
            /guard:cf      # 控制流完整性保护 (Control Flow Guard)
    )
    # 强制以标准用户权限（asInvoker）运行，关闭并禁止管理员提权与 UAC 弹窗
    target_link_options(${PROJECT_NAME} PRIVATE
            "/MANIFESTUAC:level='asInvoker' uiAccess='false'"
            "/DYNAMICBASE"   # ASLR 地址空间随机化
            "/HIGHENTROPYVA" # 64 位高熵虚拟内存
            "/NXCOMPAT"      # 数据执行保护 (DEP)
            "/guard:cf"      # 链接期控制流安全检查
    )
endif ()

# 轻量纯逻辑回归测试（仅依赖 Qt::Core，CI 构建后自动运行 ctest）
enable_testing()
add_executable(SwitchTaskTests
        tests/test_core_logic.cpp
        header/utils/CoreLogic.h)
target_include_directories(SwitchTaskTests PRIVATE header)
target_link_libraries(SwitchTaskTests PRIVATE Qt::Core)
if (MSVC)
    target_compile_options(SwitchTaskTests PRIVATE /utf-8 /W4 /permissive-)
endif ()
add_test(NAME CoreLogicTests COMMAND SwitchTaskTests)
