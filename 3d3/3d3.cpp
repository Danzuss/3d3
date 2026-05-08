#include <windows.h>
#include <stdlib.h>
#include <tchar.h>
#include <vector>

// Глобальные переменные для управления экранами
enum Scene { DITHERING = 0, SMOOTHING = 1 };
Scene currentScene = DITHERING;

// Прототипы
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
void DrawDitheringScene(HDC hdc, int w, int h, HDC memDC);
void DrawSmoothingScene(HDC hdc, int w, int h, HDC memDC);
int grayToLevel(int gray);
int linearPattern(int level, int x, int y);
int chessboardPattern(int level, int x, int y);
void DrawHistogram(HDC hdc, int startX, int startY, int width, int height);

int APIENTRY _tWinMain(HINSTANCE hInstance, HINSTANCE hPrev, LPTSTR lpCmdLine, int nCmdShow) {
    WNDCLASSEX wcex = { sizeof(WNDCLASSEX), CS_HREDRAW | CS_VREDRAW, WndProc, 0, 0, hInstance,
                        LoadIcon(NULL, IDI_APPLICATION), LoadCursor(NULL, IDC_ARROW),
                        (HBRUSH)(COLOR_WINDOW + 1), NULL, _T("DitheringSmoothingWin"), NULL };
    RegisterClassEx(&wcex);

    HWND hWnd = CreateWindow(_T("DitheringSmoothingWin"), _T("A/D to Switch | 1-Dithering, 2-Smoothing"),
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, 0, 1200, 850, nullptr, nullptr, hInstance, nullptr);

    ShowWindow(hWnd, nCmdShow);
    UpdateWindow(hWnd);

    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return (int)msg.wParam;
}

// --- ФУНКЦИИ СГЛАЖИВАНИЯ ---

COLORREF GetAverageColor(HDC memDC, int x, int y, int w, int h, int radius) {
    long long rSum = 0, gSum = 0, bSum = 0;
    int count = 0;

    for (int dy = -radius; dy <= radius; dy++) {
        for (int dx = -radius; dx <= radius; dx++) {
            if (dx == 0 && dy == 0) continue; // исключаем сам пиксель по заданию
            int nx = x + dx;
            int ny = y + dy;
            if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                COLORREF c = GetPixel(memDC, nx, ny);
                rSum += GetRValue(c);
                gSum += GetGValue(c);
                bSum += GetBValue(c);
                count++;
            }
        }
    }
    if (count == 0) return GetPixel(memDC, x, y);
    return RGB(rSum / count, gSum / count, bSum / count);
}

void ApplySmoothing(HDC hdcDest, HDC hdcSrc, int w, int h, int passes, int radius, int offX, int offY) {
    HDC tempDC1 = CreateCompatibleDC(hdcDest);
    HBITMAP bmp1 = CreateCompatibleBitmap(hdcDest, w, h);
    SelectObject(tempDC1, bmp1);
    BitBlt(tempDC1, 0, 0, w, h, hdcSrc, 0, 0, SRCCOPY);

    HDC tempDC2 = CreateCompatibleDC(hdcDest);
    HBITMAP bmp2 = CreateCompatibleBitmap(hdcDest, w, h);
    SelectObject(tempDC2, bmp2);

    for (int p = 0; p < passes; p++) {
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                SetPixel(tempDC2, x, y, GetAverageColor(tempDC1, x, y, w, h, radius));
            }
        }
        BitBlt(tempDC1, 0, 0, w, h, tempDC2, 0, 0, SRCCOPY);
    }

    BitBlt(hdcDest, offX, offY, w, h, tempDC1, 0, 0, SRCCOPY);

    DeleteObject(bmp1); DeleteDC(tempDC1);
    DeleteObject(bmp2); DeleteDC(tempDC2);
}

// --- ОТРИСОВКА ЭКРАНОВ ---

void DrawDitheringScene(HDC hdc, int w, int h, HDC memDC) {
    TextOut(hdc, 20, 5, L"SCREEN 1: DITHERING (Linear & Chessboard)", 41);
    int ww = w * 3, hh = h * 3;

    // Линейное
    int offX1 = 50, offY1 = 30;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            int gray = (GetRValue(GetPixel(memDC, x, y)) + GetGValue(GetPixel(memDC, x, y)) + GetBValue(GetPixel(memDC, x, y))) / 3;
            int level = grayToLevel(gray);
            for (int dy = 0; dy < 3; dy++) {
                for (int dx = 0; dx < 3; dx++) {
                    int black = linearPattern(level, dx, dy);
                    SetPixel(hdc, offX1 + x * 3 + dx, offY1 + y * 3 + dy, black ? RGB(0, 0, 0) : RGB(255, 255, 255));
                }
            }
        }
    }
    DrawHistogram(hdc, offX1, offY1, ww, hh);

    // Шахматное
    int offX2 = 700, offY2 = 30;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            int gray = (GetRValue(GetPixel(memDC, x, y)) + GetGValue(GetPixel(memDC, x, y)) + GetBValue(GetPixel(memDC, x, y))) / 3;
            int level = grayToLevel(gray);
            for (int dy = 0; dy < 3; dy++) {
                for (int dx = 0; dx < 3; dx++) {
                    int black = chessboardPattern(level, dx, dy);
                    SetPixel(hdc, offX2 + x * 3 + dx, offY2 + y * 3 + dy, black ? RGB(0, 0, 0) : RGB(255, 255, 255));
                }
            }
        }
    }
    DrawHistogram(hdc, offX2, offY2, ww, hh);
}

void DrawSmoothingScene(HDC hdc, int w, int h, HDC memDC) {
    TextOut(hdc, 20, 5, L"SCREEN 2: SMOOTHING (3x3 vs 5x5)", 32);

    // 3x3 - 3 прохода
    TextOut(hdc, 50, 30, L"Matrix 3x3, 3 passes", 20);
    ApplySmoothing(hdc, memDC, w, h, 3, 1, 50, 50);

    // 5x5 - 1 проход (для сравнения размытия)
    TextOut(hdc, 300, 30, L"Matrix 5x5, 1 pass", 18);
    ApplySmoothing(hdc, memDC, w, h, 1, 2, 300, 50);

    // Гистограммы для сглаженных изображений тоже можно вызвать здесь
    DrawHistogram(hdc, 50, 50, w, h);
    DrawHistogram(hdc, 300, 50, w, h);
}

// --- СЛУЖЕБНЫЕ ФУНКЦИИ ---

LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_KEYDOWN:
        if (wParam == 'A' || wParam == 'a') { currentScene = DITHERING; InvalidateRect(hWnd, NULL, TRUE); }
        if (wParam == 'D' || wParam == 'd') { currentScene = SMOOTHING; InvalidateRect(hWnd, NULL, TRUE); }
        break;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        HBITMAP hBmp = (HBITMAP)LoadImage(NULL, L"2.bmp", IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE);
        if (hBmp) {
            BITMAP bm; GetObject(hBmp, sizeof(bm), &bm);
            int w = min(bm.bmWidth, 150); // чуть меньше, чтобы влезло на экран
            int h = min(bm.bmHeight, 150);
            HDC memDC = CreateCompatibleDC(hdc);
            SelectObject(memDC, hBmp);

            if (currentScene == DITHERING) DrawDitheringScene(hdc, w, h, memDC);
            else DrawSmoothingScene(hdc, w, h, memDC);

            DeleteDC(memDC); DeleteObject(hBmp);
        }
        EndPaint(hWnd, &ps);
    } break;
    case WM_DESTROY: PostQuitMessage(0); break;
    default: return DefWindowProc(hWnd, msg, wParam, lParam);
    }
    return 0;
}

// Вставьте здесь ваши функции grayToLevel, patterns и DrawHistogram из предыдущего кода
int grayToLevel(int gray) { return (gray * 9) / 255; }
int linearPattern(int level, int x, int y) {
    int order[3][3] = { {0, 1, 2}, {3, 4, 5}, {6, 7, 8} };
    return (order[y][x] < (9 - level)) ? 1 : 0;
}
int chessboardPattern(int level, int x, int y) {
    int order[3][3] = { {0, 4, 1}, {7, 8, 5}, {3, 6, 2} };
    return (order[y][x] < (9 - level)) ? 1 : 0;
}
void DrawHistogram(HDC hdc, int startX, int startY, int width, int height) {
    std::vector<int> colCount(width, 0);
    HPEN hPen = CreatePen(PS_SOLID, 1, RGB(200, 0, 0));
    SelectObject(hdc, hPen);
    for (int y = 0; y < height; y++) {
        int rowCount = 0;
        for (int x = 0; x < width; x++) {
            if (GetRValue(GetPixel(hdc, startX + x, startY + y)) < 128) { rowCount++; colCount[x]++; }
        }
        if (y % 2 == 0) { MoveToEx(hdc, startX + width + 5, startY + y, NULL); LineTo(hdc, startX + width + 5 + (rowCount / 2), startY + y); }
    }
    for (int x = 0; x < width; x++) {
        if (x % 2 == 0) { MoveToEx(hdc, startX + x, startY + height + 5, NULL); LineTo(hdc, startX + x, startY + height + 5 + (colCount[x] / 2)); }
    }
    DeleteObject(hPen);
}