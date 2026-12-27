#pragma once
#include "taskbarhush.h"

namespace ui {
// The primary language covers both simplified and traditional Chinese locales.
constexpr bool isChinese(LANGID id) {
    return PRIMARYLANGID(id) == LANG_CHINESE;
}

inline bool chinese() {
    static const bool useChinese = isChinese(GetUserDefaultUILanguage());
    return useChinese;
}

struct Text {
    const wchar_t *zh;
    const wchar_t *en;
};

inline const wchar_t *text(const Text &entry) {
    return chinese() ? entry.zh : entry.en;
}

inline LANGID dialogLanguage() {
    return chinese() ? MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED)
                     : MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US);
}

constexpr Text resume{L"恢复鼠标拦截",
    L"Resume mouse blocking"};
constexpr Text pause{L"暂停鼠标拦截",
    L"Pause mouse blocking"};
constexpr Text transparency{L"任务栏透明（可选）",
    L"Taskbar transparency (optional)"};
constexpr Text pending{L"正在请求透明…（点击取消）",
    L"Requesting transparency… (click to cancel)"};
constexpr Text requested{L"已请求透明（点击关闭）",
    L"Transparency requested (click to turn off)"};
constexpr Text failed{L"透明请求失败（点击重试）",
    L"Transparency request failed (click to retry)"};
constexpr Text disableTransparency{L"关闭任务栏透明",
    L"Turn off taskbar transparency"};
constexpr Text moveStartup{L"将开机自启切换到当前位置",
    L"Use this copy at sign-in"};
constexpr Text startup{L"开机自启",
    L"Run at sign-in"};
constexpr Text exitApp{L"退出 TaskbarHush",
    L"Exit TaskbarHush"};
constexpr Text resumeError{L"无法恢复鼠标拦截。",
    L"Could not resume mouse blocking."};
constexpr Text guardSaveError{L"无法保存拦截设置，请检查用户配置目录写入权限。",
    L"Could not save mouse blocking settings. Check write access to the settings folder."};
constexpr Text startupError{L"无法修改开机自启，请检查目录权限和同名启动项。",
    L"Could not change the sign-in setting. Check folder permissions and existing startup entries."};
constexpr Text confirm{L"此功能会加载 ExplorerTAP。若正在使用 TranslucentTB 等美化工具，请保持关闭。继续开启吗？",
    L"This will load ExplorerTAP. Leave it off if you use TranslucentTB or another taskbar styling app. Enable transparency?"};
constexpr Text timerError{L"无法启动鼠标拦截定时器，请尝试恢复拦截。",
    L"Could not start the mouse blocking timer. Try resuming mouse blocking."};
constexpr Text appearanceSaveError{L"无法保存透明设置，请检查用户配置目录写入权限。",
    L"Could not save transparency settings. Check write access to the settings folder."};
constexpr Text workerError{L"无法启动透明功能，鼠标拦截不受影响。",
    L"Could not start taskbar transparency. Mouse blocking is unaffected."};
constexpr Text restoreError{L"任务栏背景恢复失败，请检查资源管理器。",
    L"Could not restore the taskbar background. Check Windows Explorer."};
constexpr Text applyError{L"无法应用任务栏透明，可在托盘菜单重试或关闭。鼠标拦截不受影响。",
    L"Could not apply transparency. Retry or turn it off in the tray menu. Mouse blocking is unaffected."};
} // namespace ui
