#ifdef GEODE_IS_WINDOWS
#include <Windows.h>
#include <dwmapi.h>
static HICON g_iconBig = nullptr;
static HICON g_iconSmall = nullptr;

static void setWindowIcon(HWND hwnd, asp::fs::Path const& iconPath) {
    if (!hwnd || iconPath.empty()) return;

    auto path = geode::utils::string::utf8ToWide(iconPath.string());

    if (!g_iconBig) {
        g_iconBig = (HICON)LoadImageW(
            nullptr, path.c_str(), IMAGE_ICON,
            0, 0, LR_LOADFROMFILE | LR_DEFAULTSIZE
        );
    }

    if (!g_iconSmall) {
        g_iconSmall = (HICON)LoadImageW(
            nullptr, path.c_str(), IMAGE_ICON,
            0, 0, LR_LOADFROMFILE | LR_DEFAULTSIZE
        );
    }

    if (g_iconBig) {
        SendMessageW(hwnd, WM_SETICON, ICON_BIG, (LPARAM)g_iconBig);
        SetClassLongPtrW(hwnd, GCLP_HICON, (LONG_PTR)g_iconBig);
    }

    if (g_iconSmall) {
        SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)g_iconSmall);
        SetClassLongPtrW(hwnd, GCLP_HICONSM, (LONG_PTR)g_iconSmall);
    }

    DrawMenuBar(hwnd);
}

#include <Geode/modify/CCEGLView.hpp>
class $modify(cocos2d::CCEGLView) {
    void setupWindow(cocos2d::CCRect rect) {
        cocos2d::CCEGLView::setupWindow(rect);

        auto iconPath = geode::Mod::get()->getResourcesDir() / "icon.ico";

        if (HDC hdc = wglGetCurrentDC()) {
            if (HWND hwnd = WindowFromDC(hdc)) {
                SetWindowTextW(hwnd, L"RusDash GDPS");

                BOOL dark = TRUE;
                DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));

                setWindowIcon(hwnd, iconPath);
            }
        }

        if (HWND console = GetConsoleWindow()) {
            SetWindowTextW(console, L"RusDash Console");
        }
    }
};

$on_mod(Loaded) {
    if (HWND hwnd = FindWindowW(nullptr, L"RusDash GDPS")) {
        setWindowIcon(hwnd, geode::Mod::get()->getResourcesDir() / "icon.ico");
    }
}
#endif