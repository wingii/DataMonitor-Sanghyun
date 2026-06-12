#pragma once
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include "SampleRepository.h"
#include "OrderRepository.h"

// ============================================================
//  ANSI 색상 코드 (Windows 10+ 가상 터미널 모드 필요)
// ============================================================
#define CLR_RESET    "\033[0m"
#define CLR_BOLD     "\033[1m"
#define CLR_RED      "\033[91m"
#define CLR_GREEN    "\033[92m"
#define CLR_YELLOW   "\033[93m"
#define CLR_CYAN     "\033[96m"
#define CLR_WHITE    "\033[97m"
#define CLR_DIM      "\033[2m"

// ============================================================
//  Dashboard  -  콘솔 실시간 모니터링 대시보드 렌더러
// ============================================================
class Dashboard {
public:
    static constexpr int LOW_STOCK_THRESHOLD = 30;
    static constexpr int WIDTH = 74;

    void render(SampleRepository& sRepo, OrderRepository& oRepo) {
        auto samples = sRepo.getAll();
        auto orders  = oRepo.getAll();

        std::sort(samples.begin(), samples.end(),
            [](const Sample& a, const Sample& b){ return a.sampleId < b.sampleId; });
        std::sort(orders.begin(), orders.end(),
            [](const Order& a, const Order& b){ return a.orderId < b.orderId; });

        std::map<std::string, std::string> nameMap;
        for (const auto& s : samples)
            nameMap[s.sampleId] = s.sampleName;

        std::vector<Sample> lowStock;
        for (const auto& s : samples)
            if (s.currentStock <= LOW_STOCK_THRESHOLD)
                lowStock.push_back(s);

        int pending = 0, processing = 0, completed = 0;
        for (const auto& o : orders) {
            if      (o.status == "Pending")    ++pending;
            else if (o.status == "Processing") ++processing;
            else if (o.status == "Completed")  ++completed;
        }

        printHeader(currentTimestamp(), (int)lowStock.size());
        printSampleSection(samples, lowStock);
        printOrderSummary((int)orders.size(), pending, processing, completed);
        printOrderTable(orders, nameMap);
        printSampleStats(samples, orders);
        printAlerts(lowStock);
        printFooter();
    }

private:
    // ── 섹션 렌더러 ──────────────────────────────────────────

    static void printHeader(const std::string& ts, int alertCount) {
        sep('=');
        printf(CLR_BOLD CLR_CYAN
               "  %-58s" CLR_RESET "\n",
               "  시료 . 주문  모니터링 대시보드");
        printf(CLR_DIM "  갱신: %s", ts.c_str());
        if (alertCount > 0)
            printf("   " CLR_RESET CLR_RED CLR_BOLD "[ 경고 %d건 ]" CLR_RESET, alertCount);
        printf(CLR_RESET "\n");
        sep('=');
        printf("\n");
    }

    static void printSampleSection(const std::vector<Sample>& samples,
                                   const std::vector<Sample>& lowStock) {
        sectionHeader(1, "시료 현황", (int)samples.size());

        if (samples.empty()) { printf("  " CLR_DIM "(데이터 없음)" CLR_RESET "\n\n"); return; }

        printf(CLR_BOLD "  %-6s  %-16s  %6s  %8s  %11s  %s\n" CLR_RESET,
               "ID", "시료명", "재고", "수율(%)", "생산시간(h)", "상태");
        sep('-');

        for (const auto& s : samples) {
            bool low = (s.currentStock <= LOW_STOCK_THRESHOLD);
            printf("  %-6s  %-16s  %s%6d%s  %7.1f%%  %10.1fh  %s\n",
                   s.sampleId.c_str(),
                   s.sampleName.c_str(),
                   low ? CLR_RED : CLR_WHITE,
                   s.currentStock,
                   CLR_RESET,
                   s.yield,
                   s.avgProductionTime,
                   low ? CLR_RED "⚠ 재고부족" CLR_RESET
                       : CLR_GREEN "✓ 정상" CLR_RESET);
        }
        printf("\n");
    }

    static void printOrderSummary(int total, int pending, int processing, int completed) {
        sectionHeader(2, "주문 현황 요약", total);

        if (total == 0) { printf("  " CLR_DIM "(주문 없음)" CLR_RESET "\n\n"); return; }

        printf("  전체 %d건\n\n", total);
        printBar("Pending",    pending,    total, CLR_YELLOW);
        printBar("Processing", processing, total, CLR_CYAN);
        printBar("Completed",  completed,  total, CLR_GREEN);
        printf("\n");
    }

    static void printOrderTable(const std::vector<Order>& orders,
                                const std::map<std::string, std::string>& nameMap) {
        sectionHeader(3, "주문 목록", (int)orders.size());

        if (orders.empty()) { printf("  " CLR_DIM "(주문 없음)" CLR_RESET "\n\n"); return; }

        printf(CLR_BOLD "  %-6s  %-12s  %-16s  %6s  %s\n" CLR_RESET,
               "주문ID", "고객명", "시료명", "수량", "상태");
        sep('-');

        for (const auto& o : orders) {
            auto it = nameMap.find(o.sampleId);
            const std::string& sname = (it != nameMap.end()) ? it->second : o.sampleId;
            const char* sc = statusColor(o.status);

            printf("  %-6s  %-12s  %-16s  %6d  %s[%-12s]%s\n",
                   o.orderId.c_str(),
                   o.customerName.c_str(),
                   sname.c_str(),
                   o.quantity,
                   sc, o.status.c_str(), CLR_RESET);
        }
        printf("\n");
    }

    static void printSampleStats(const std::vector<Sample>& samples,
                                 const std::vector<Order>& orders) {
        sectionHeader(4, "시료별 주문 통계", -1);

        if (samples.empty()) { printf("  " CLR_DIM "(데이터 없음)" CLR_RESET "\n\n"); return; }

        printf(CLR_BOLD "  %-16s  %6s  %8s  %8s  %8s\n" CLR_RESET,
               "시료명", "주문수", "총수량", "처리중", "완료");
        sep('-');

        for (const auto& s : samples) {
            int cnt = 0, qty = 0, inprog = 0, done = 0;
            for (const auto& o : orders) {
                if (o.sampleId != s.sampleId) continue;
                ++cnt; qty += o.quantity;
                if (o.status == "Processing") ++inprog;
                if (o.status == "Completed")  ++done;
            }
            printf("  %-16s  %6d  %8d  %s%8d%s  %s%8d%s\n",
                   s.sampleName.c_str(), cnt, qty,
                   inprog > 0 ? CLR_CYAN  : CLR_DIM, inprog, CLR_RESET,
                   done   > 0 ? CLR_GREEN : CLR_DIM, done,   CLR_RESET);
        }
        printf("\n");
    }

    static void printAlerts(const std::vector<Sample>& lowStock) {
        sectionHeader(5, "경고", (int)lowStock.size());

        if (lowStock.empty()) {
            printf("  " CLR_GREEN "이상 없음" CLR_RESET "\n\n");
        } else {
            for (const auto& s : lowStock) {
                printf("  " CLR_RED CLR_BOLD "⚠" CLR_RESET
                       "  [%s] %s  —  현재 재고 " CLR_RED "%d" CLR_RESET
                       " / 임계값 %d\n",
                       s.sampleId.c_str(), s.sampleName.c_str(),
                       s.currentStock, LOW_STOCK_THRESHOLD);
            }
            printf("\n");
        }
    }

    static void printFooter() {
        sep('-');
        printf("  [Q] 종료   [R] 새로고침\n");
        sep('-');
    }

    // ── 공용 헬퍼 ────────────────────────────────────────────

    static void sep(char c) {
        for (int i = 0; i < WIDTH; ++i) putchar(c);
        putchar('\n');
    }

    static void sectionHeader(int idx, const char* title, int count) {
        if (count >= 0)
            printf(CLR_BOLD "  [%d] %s  (%d건)\n" CLR_RESET, idx, title, count);
        else
            printf(CLR_BOLD "  [%d] %s\n" CLR_RESET, idx, title);
        sep('-');
    }

    static void printBar(const char* label, int count, int total, const char* color) {
        constexpr int BAR_W = 24;
        int filled = total > 0 ? (count * BAR_W + total / 2) / total : 0;
        double pct  = total > 0 ? 100.0 * count / total : 0.0;

        printf("  %s%-12s%s  %s", color, label, CLR_RESET, color);
        for (int i = 0; i < BAR_W; ++i) printf(i < filled ? "\xe2\x96\x88" : "\xe2\x96\x91");
        printf("%s  %3d건  (%5.1f%%)\n", CLR_RESET, count, pct);
    }

    static const char* statusColor(const std::string& status) {
        if (status == "Pending")    return CLR_YELLOW;
        if (status == "Processing") return CLR_CYAN;
        if (status == "Completed")  return CLR_GREEN;
        return CLR_WHITE;
    }

    static std::string currentTimestamp() {
        time_t now = time(nullptr);
        struct tm t{};
        localtime_s(&t, &now);
        char buf[32];
        strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &t);
        return buf;
    }
};
