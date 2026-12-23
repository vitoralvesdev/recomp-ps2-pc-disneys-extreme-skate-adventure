#include "Common.h"
#include "TTY.h"
#include "ps2_log.h"
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <mutex>
#include <vector>

namespace ps2_stubs
{
    namespace
    {
        void traceLoaderMilestone(const std::string &message)
        {
            struct LoaderTrace
            {
                struct Row
                {
                    double elapsedMs;
                    double deltaMs;
                    std::string event;
                    std::string message;
                };
                std::mutex mutex;
                std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
                std::chrono::steady_clock::time_point previous = start;
                std::vector<Row> rows;
                bool enabled = std::getenv("DISNEY_LOADER_TIMING") != nullptr;

                void writeCsv()
                {
                    if (!enabled)
                        return;
                    std::ofstream out("analysis/loader-timing.csv", std::ios::trunc);
                    if (!out)
                        return;
                    out << "elapsed_ms,delta_ms,event,message\n";
                    for (const auto &row : rows)
                        out << row.elapsedMs << ',' << row.deltaMs << ',' << row.event << ",\""
                            << row.message << "\"\n";
                }
            };
            static LoaderTrace trace;
            if (message == "__flush_loader_timing__")
            {
                std::lock_guard<std::mutex> lock(trace.mutex);
                trace.writeCsv();
                return;
            }
            if (!trace.enabled)
                return;

            const char *event = nullptr;
            if (message.find("cleanup_before_loading_level") != std::string::npos)
                event = "cleanup_begin";
            else if (message.find("CLEANING UP SYSTEM") != std::string::npos)
                event = "cleanup_system";
            else if (message.find("Loading Scene") != std::string::npos)
                event = message.find("done") != std::string::npos ? "scene_done" : "scene_begin";
            else if (message.find("load time for file") != std::string::npos)
                event = "file_loaded";
            else if (message.find("about to load pip file") != std::string::npos)
                event = "pip_begin";
            else if (message.find("CAREER_STARTED") != std::string::npos)
                event = "career_started";
            else if (message.find("starting a run") != std::string::npos)
                event = "run_started";
            if (!event)
                return;

            std::lock_guard<std::mutex> lock(trace.mutex);
            const auto now = std::chrono::steady_clock::now();
            const auto elapsedMs = std::chrono::duration<double, std::milli>(now - trace.start).count();
            const auto deltaMs = std::chrono::duration<double, std::milli>(now - trace.previous).count();
            trace.previous = now;
            std::string csvMessage = message;
            for (char &ch : csvMessage)
                if (ch == '\r' || ch == '\n' || ch == ',' || ch == '"')
                    ch = ' ';
            trace.rows.push_back({elapsedMs, deltaMs, event, std::move(csvMessage)});
        }

        void flushLoaderTiming()
        {
            traceLoaderMilestone("__flush_loader_timing__");
        }
    }

    void sceFlushLoaderTiming()
    {
        flushLoaderTiming();
    }

    void scePrintf(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        uint32_t format_addr = getRegU32(ctx, 4);
        const std::string formatOwned = readPs2CStringBounded(rdram, runtime, format_addr, 1024);
        if (format_addr == 0)
            return;
        std::string rendered = formatPs2StringWithArgs(rdram, ctx, runtime, formatOwned.c_str(), 1);
        if (rendered.size() > 2048)
            rendered.resize(2048);
        traceLoaderMilestone(rendered);
        PS2_IF_AGRESSIVE_LOGS({
            const std::string logLine = sanitizeForLog(rendered);
            uint32_t count = 0;
            {
                std::lock_guard<std::mutex> lock(g_printfLogMutex);
                count = ++g_printfLogCount;
            }
            if (count <= kMaxPrintfLogs)
            {
                RUNTIME_LOG("PS2 scePrintf: " << logLine);
                RUNTIME_LOG(std::flush);
            }
            else if (count == kMaxPrintfLogs + 1)
            {
                std::cerr << "PS2 printf logging suppressed after " << kMaxPrintfLogs << " lines" << std::endl;
            }
        });
    }

    void sceResetttyinit(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        TODO_NAMED("sceResetttyinit", rdram, ctx, runtime);
    }

    void sceTtyHandler(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        TODO_NAMED("sceTtyHandler", rdram, ctx, runtime);
    }

    void sceTtyInit(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        TODO_NAMED("sceTtyInit", rdram, ctx, runtime);
    }

    void sceTtyRead(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        TODO_NAMED("sceTtyRead", rdram, ctx, runtime);
    }

    void sceTtyWrite(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        TODO_NAMED("sceTtyWrite", rdram, ctx, runtime);
    }
}
