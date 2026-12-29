
#ifndef UNICODE
#define UNICODE
#endif

#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <commdlg.h>
#include <string>
#include <vector>

namespace {

constexpr wchar_t kFrameClass[] = L"CadStreamMDIFrame";
constexpr wchar_t kChildClass[] = L"CadStreamMDIChild";

constexpr UINT IDM_FILE_OPEN = 1001;
constexpr UINT IDM_FILE_EXIT = 1002;
constexpr UINT IDM_WIN_CASCADE = 2001;
constexpr UINT IDM_WIN_TILE_H = 2002;
constexpr UINT IDM_WIN_TILE_V = 2003;
constexpr UINT IDM_WIN_CLOSE_ALL = 2004;
constexpr UINT IDM_FIRST_CHILD = 50000;

struct DocumentSession {
    std::wstring filePath;
    std::wstring title;
    // Buoc sau se them: Document doc; Camera camera; std::vector<std::wstring> warnings;
};

HWND g_hFrame = nullptr;
HWND g_hMDIClient = nullptr;
HINSTANCE g_hInst = nullptr;

std::wstring extractFileName(const std::wstring& path) {
    size_t pos = path.find_last_of(L"\\/");
    return (pos == std::wstring::npos) ? path : path.substr(pos + 1);
}

HMENU buildMainMenu() {
    HMENU hMenu = CreateMenu();

    HMENU hFile = CreatePopupMenu();
    AppendMenuW(hFile, MF_STRING, IDM_FILE_OPEN, L"&Open DXF...\tCtrl+O");
    AppendMenuW(hFile, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hFile, MF_STRING, IDM_FILE_EXIT, L"E&xit");
    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hFile), L"&File");

    HMENU hWindow = CreatePopupMenu();
    AppendMenuW(hWindow, MF_STRING, IDM_WIN_CASCADE, L"&Cascade");
    AppendMenuW(hWindow, MF_STRING, IDM_WIN_TILE_H, L"Tile &Horizontally");
    AppendMenuW(hWindow, MF_STRING, IDM_WIN_TILE_V, L"Tile &Vertically");
    AppendMenuW(hWindow, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hWindow, MF_STRING, IDM_WIN_CLOSE_ALL, L"Close &All");
    AppendMenuW(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hWindow), L"&Window");

    return hMenu;
}

HWND createDocumentChild(const std::wstring& filePath) {
    auto* session = new DocumentSession();
    session->filePath = filePath;
    session->title = extractFileName(filePath);

    MDICREATESTRUCTW mcs{};
    mcs.szClass = kChildClass;
    mcs.szTitle = session->title.c_str();
    mcs.hOwner = g_hInst;
    mcs.x = CW_USEDEFAULT;
    mcs.y = CW_USEDEFAULT;
    mcs.cx = CW_USEDEFAULT;
    mcs.cy = CW_USEDEFAULT;
    mcs.style = MDIS_ALLCHILDSTYLES;
    mcs.lParam = reinterpret_cast<LPARAM>(session);

    HWND hChild = reinterpret_cast<HWND>(
        SendMessageW(g_hMDIClient, WM_MDICREATE, 0, reinterpret_cast<LPARAM>(&mcs))
    );
    if (!hChild) {
        delete session;
    }
    return hChild;
}

void openDxfFilesDialog(HWND hOwner) {
    // Buffer lon de chua danh sach nhieu file khi bat OFN_ALLOWMULTISELECT
    std::vector<wchar_t> buf(32768, L'\0');

    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hOwner;
    ofn.lpstrFilter = L"DXF Files (*.dxf)\0*.dxf\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = buf.data();
    ofn.nMaxFile = static_cast<DWORD>(buf.size());
    ofn.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_ALLOWMULTISELECT;

    if (!GetOpenFileNameW(&ofn)) {
        return;
    }

    const wchar_t* p = buf.data();
    std::wstring first = p;
    p += first.size() + 1;

    if (*p == L'\0') {
        // Chi chon 1 file
        createDocumentChild(first);
    } else {
        // Chon nhieu file: first la thu muc, cac chuoi tiep theo la ten file
        std::wstring dir = first;
        if (!dir.empty() && dir.back() != L'\\' && dir.back() != L'/') {
            dir.push_back(L'\\');
        }
        while (*p != L'\0') {
            std::wstring fileName = p;
            createDocumentChild(dir + fileName);
            p += fileName.size() + 1;
        }
    }
}

BOOL CALLBACK closeAllChildrenProc(HWND hwnd, LPARAM) {
    HWND hOwner = GetParent(hwnd);
    if (hwnd == hOwner) return TRUE;
    SendMessageW(hOwner, WM_MDIDESTROY, reinterpret_cast<WPARAM>(hwnd), 0);
    return TRUE;
}

LRESULT CALLBACK childWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* session = reinterpret_cast<DocumentSession*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (msg) {
    case WM_CREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        auto* mcs = reinterpret_cast<MDICREATESTRUCTW*>(cs->lpCreateParams);
        session = reinterpret_cast<DocumentSession*>(mcs->lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(session));
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);

        RECT rc{};
        GetClientRect(hwnd, &rc);
        FillRect(hdc, &rc, reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));

        SetBkMode(hdc, TRANSPARENT);
        std::wstring info = L"File: " + (session ? session->filePath : L"(none)") +
                            L"\n(Buoc tiep theo: ve ban ve DXF tai day)";
        RECT textRc = rc;
        textRc.left += 16;
        textRc.top += 16;
        DrawTextW(hdc, info.c_str(), -1, &textRc, DT_LEFT | DT_TOP);

        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_NCDESTROY: {
        delete session;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        break;
    }
    }
    return DefMDIChildProcW(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK frameWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        CLIENTCREATESTRUCT ccs{};
        ccs.hWindowMenu = GetSubMenu(GetMenu(hwnd), 1); // Menu Window
        ccs.idFirstChild = IDM_FIRST_CHILD;

        g_hMDIClient = CreateWindowExW(
            WS_EX_CLIENTEDGE,
            L"MDICLIENT",
            nullptr,
            WS_CHILD | WS_CLIPCHILDREN | WS_VSCROLL | WS_HSCROLL | WS_VISIBLE,
            0, 0, 0, 0,
            hwnd,
            reinterpret_cast<HMENU>(1),
            g_hInst,
            &ccs
        );
        return g_hMDIClient ? 0 : -1;
    }
    case WM_SIZE: {
        if (g_hMDIClient) {
            MoveWindow(g_hMDIClient, 0, 0, LOWORD(lParam), HIWORD(lParam), TRUE);
        }
        return 0;
    }
    case WM_COMMAND: {
        switch (LOWORD(wParam)) {
        case IDM_FILE_OPEN:
            openDxfFilesDialog(hwnd);
            return 0;
        case IDM_FILE_EXIT:
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
            return 0;
        case IDM_WIN_CASCADE:
            SendMessageW(g_hMDIClient, WM_MDIICONARRANGE, 0, 0);
            SendMessageW(g_hMDIClient, WM_MDICASCADE, 0, 0);
            return 0;
        case IDM_WIN_TILE_H:
            SendMessageW(g_hMDIClient, WM_MDITILE, MDITILE_HORIZONTAL, 0);
            return 0;
        case IDM_WIN_TILE_V:
            SendMessageW(g_hMDIClient, WM_MDITILE, MDITILE_VERTICAL, 0);
            return 0;
        case IDM_WIN_CLOSE_ALL:
            EnumChildWindows(g_hMDIClient, closeAllChildrenProc, 0);
            return 0;
        }
        break;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefFrameProcW(hwnd, g_hMDIClient, msg, wParam, lParam);
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    g_hInst = hInstance;

    WNDCLASSEXW wcFrame{};
    wcFrame.cbSize = sizeof(wcFrame);
    wcFrame.lpfnWndProc = frameWndProc;
    wcFrame.hInstance = hInstance;
    wcFrame.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wcFrame.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wcFrame.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_APPWORKSPACE + 1);
    wcFrame.lpszClassName = kFrameClass;
    wcFrame.hIconSm = LoadIconW(nullptr, IDI_APPLICATION);
    RegisterClassExW(&wcFrame);

    WNDCLASSEXW wcChild{};
    wcChild.cbSize = sizeof(wcChild);
    wcChild.lpfnWndProc = childWndProc;
    wcChild.hInstance = hInstance;
    wcChild.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wcChild.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wcChild.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH));
    wcChild.lpszClassName = kChildClass;
    wcChild.style = CS_HREDRAW | CS_VREDRAW;
    RegisterClassExW(&wcChild);

    HMENU hMenu = buildMainMenu();
    g_hFrame = CreateWindowExW(
        0,
        kFrameClass,
        L"2dCADstream v0.1 (MDI)",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 1100, 700,
        nullptr,
        hMenu,
        hInstance,
        nullptr
    );

    ShowWindow(g_hFrame, nCmdShow);
    UpdateWindow(g_hFrame);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        if (!TranslateMDISysAccel(g_hMDIClient, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return static_cast<int>(msg.wParam);
}