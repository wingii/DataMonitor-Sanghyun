#include <cstdio>
#include <string>
#include <io.h>         // _dup(), _dup2(), _close()
#include <fcntl.h>      // _O_WRONLY, _O_TEXT
#include <share.h>      // _SH_DENYNO
#include <sys/stat.h>   // _S_IWRITE
#include <conio.h>      // _kbhit(), _getch()
#include <windows.h>    // Sleep(), SetConsoleOutputCP()
#include "Dashboard.h"

// ============================================================
//  DataMonitor  -  저장된 시료·주문 데이터 실시간 대시보드
//
//  사용법:
//    DataMonitor.exe [--samples=경로] [--orders=경로]
//
//  기본값:
//    --samples=samples.json
//    --orders=orders.json
//
//  조작키:
//    Q  종료
//    R  새로고침
// ============================================================

static void enableUtf8AndAnsi() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    // ANSI 이스케이프 코드 활성화 (Windows 10 가상 터미널)
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(hOut, &mode))
        SetConsoleMode(hOut, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);

    // Quick Edit Mode 비활성화: 마우스 클릭으로 프로그램이 일시정지되는 현상 방지
    HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
    DWORD inMode = 0;
    if (GetConsoleMode(hIn, &inMode))
        SetConsoleMode(hIn, (inMode & ~ENABLE_QUICK_EDIT_MODE) | ENABLE_EXTENDED_FLAGS);
}

// Repository 로딩 메시지(stdout/stderr)를 숨기기 위해
// _dup/_dup2 로 fd를 임시 교체한다 (freopen_s 는 Win32 핸들을 오염시켜 system() 행 유발).
static void suppressStdout(bool on) {
    static int savedOut = -1;
    static int savedErr = -1;

    if (on) {
        fflush(stdout);
        fflush(stderr);
        savedOut = _dup(_fileno(stdout));
        savedErr = _dup(_fileno(stderr));
        int nulFd = -1;
        _sopen_s(&nulFd, "NUL", _O_WRONLY | _O_TEXT, _SH_DENYNO, _S_IWRITE);
        if (nulFd != -1) {
            _dup2(nulFd, _fileno(stdout));
            _dup2(nulFd, _fileno(stderr));
            _close(nulFd);
        }
    } else {
        fflush(stdout);
        fflush(stderr);
        if (savedOut != -1) { _dup2(savedOut, _fileno(stdout)); _close(savedOut); savedOut = -1; }
        if (savedErr != -1) { _dup2(savedErr, _fileno(stderr)); _close(savedErr); savedErr = -1; }
    }
}

// ──────────────────────────────────────────────
//  메인
// ──────────────────────────────────────────────
int main(int argc, char* argv[]) {
    enableUtf8AndAnsi();

    // 기본 설정
    std::string samplesPath = "samples.json";
    std::string ordersPath  = "orders.json";

    // 커맨드라인 파싱
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto val = [&](const std::string& prefix) -> std::string {
            if (a.size() > prefix.size() && a.substr(0, prefix.size()) == prefix)
                return a.substr(prefix.size());
            return {};
        };
        if (auto v = val("--samples="); !v.empty()) samplesPath = v;
        if (auto v = val("--orders=");  !v.empty()) ordersPath  = v;
    }

    // 시작 안내
    printf("\033[96m");
    printf("========================================\n");
    printf("  DataMonitor  시작\n");
    printf("========================================\n");
    printf("\033[0m");
    printf("  시료 파일  : %s\n", samplesPath.c_str());
    printf("  주문 파일  : %s\n", ordersPath.c_str());
    printf("\n");
    printf("  \033[93m[Q]\033[0m 종료    \033[93m[R]\033[0m 새로고침\n");
    printf("\n");
    printf("  로딩 중...\n");
    Sleep(1200);

    Dashboard dash;
    bool running = true;

    while (running) {
        suppressStdout(true);
        SampleRepository sRepo(samplesPath);
        OrderRepository  oRepo(ordersPath);
        suppressStdout(false);

        system("cls");
        dash.render(sRepo, oRepo);

        // 키 입력 대기 (자동 갱신 없음)
        while (running) {
            if (_kbhit()) {
                int ch = _getch();
                if (ch == 'q' || ch == 'Q') { running = false; break; }
                if (ch == 'r' || ch == 'R') break;   // 수동 새로고침
            }
            Sleep(100);
        }
    }

    system("cls");
    printf("\033[96mDataMonitor 종료되었습니다.\033[0m\n");
    return 0;
}
