#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include "window_win.hpp"
#endif

#include "api.hpp"
#include "http_server.hpp"
#include "simulator.hpp"

namespace fs = std::filesystem;

namespace {

void printHelp() {
    std::cout << "Royale Casino - Copyright (C) 2026 Craig Dun. All rights reserved.\n\n"
                 "Usage: blackjack [options]\n"
                 "  --window          Play in a native window (default for Blackjack.exe)\n"
                 "  --browser         Play in your web browser instead (default for blackjack-cli.exe)\n"
                 "  --no-browser      Only run the server (open the URL yourself)\n"
                 "  --port <n>        HTTP port (default: first free port from 8080)\n"
                 "  --web <dir>       Directory with the web client (auto-detected by default)\n"
                 "  --simulate <n>    Run n rounds of basic strategy and print the result, then exit\n"
                 "  --decks <n>       Number of decks (1-8, default 6)\n"
                 "  --h17             Dealer hits soft 17 (default: stands)\n"
                 "  --help            Show this help\n";
}

// Console builds print to stderr; the windowed build (no console) shows a dialog instead.
void reportError(const std::string& message) {
    std::cerr << "Error: " << message << "\n";
#if defined(_WIN32) && defined(BJ_WINDOWED)
    MessageBoxA(nullptr, message.c_str(), "Royale Casino", MB_OK | MB_ICONERROR);
#endif
}

void openInBrowser(const std::string& url) {
#ifdef _WIN32
    std::system(("start \"\" \"" + url + "\"").c_str());
#else
    std::system(("xdg-open \"" + url + "\" >/dev/null 2>&1 &").c_str());
#endif
}

fs::path findWebRoot(const char* argv0) {
    std::vector<fs::path> bases{fs::current_path()};
    std::error_code ec;
    fs::path exeDir = fs::absolute(argv0, ec).parent_path();
    if (!ec) bases.push_back(exeDir);
    for (const fs::path& base : bases) {
        for (const char* rel : {"web", "../web", "../../web"}) {
            fs::path candidate = (base / rel).lexically_normal();
            if (fs::exists(candidate / "index.html", ec)) return candidate;
        }
    }
    return {};
}

enum class Mode { Window, Browser, ServerOnly };

}  // namespace

int main(int argc, char** argv) {
    int port = 0;  // 0 = pick the first free port starting at 8080
    int decks = 6;
    bool h17 = false;
#if defined(_WIN32) && defined(BJ_WINDOWED)
    Mode mode = Mode::Window;
#else
    Mode mode = Mode::Browser;
#endif
    long long simulateRounds = 0;
    std::string webDir;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) {
                std::cerr << "Missing value for " << a << "\n";
                std::exit(2);
            }
            return argv[++i];
        };
        try {
            if (a == "--port") port = std::stoi(next());
            else if (a == "--web") webDir = next();
            else if (a == "--no-browser") mode = Mode::ServerOnly;
            else if (a == "--browser") mode = Mode::Browser;
            else if (a == "--window") mode = Mode::Window;
            else if (a == "--simulate") simulateRounds = std::stoll(next());
            else if (a == "--decks") decks = std::stoi(next());
            else if (a == "--h17") h17 = true;
            else if (a == "--help" || a == "-h") { printHelp(); return 0; }
            else { std::cerr << "Unknown option: " << a << "\n"; printHelp(); return 2; }
        } catch (const std::exception&) {
            std::cerr << "Invalid value for " << a << "\n";
            return 2;
        }
    }

    bj::Rules rules;
    rules.decks = decks;
    rules.dealerHitsSoft17 = h17;
    rules = rules.sanitized();

    if (simulateRounds > 0) {
        std::cout << "Simulating " << simulateRounds << " rounds (" << rules.decks << " decks, "
                  << (rules.dealerHitsSoft17 ? "H17" : "S17") << ") with basic strategy...\n";
        bj::SimResult s = bj::simulate(rules, simulateRounds);
        std::cout << "Hands won/lost/pushed: " << s.handsWon << " / " << s.handsLost << " / " << s.handsPushed
                  << "\nBlackjacks:            " << s.blackjacks
                  << "\nReturn to player:      " << s.returnToPlayer() * 100.0 << "%"
                  << "\nHouse edge:            " << (1.0 - s.returnToPlayer()) * 100.0 << "%\n";
        return 0;
    }

    fs::path web = webDir.empty() ? findWebRoot(argv[0]) : fs::path(webDir);
    if (web.empty() || !fs::exists(web / "index.html")) {
        reportError("Could not find the game files (web/index.html). Keep the 'web' folder next to the program.");
        return 1;
    }

    bj::Api api(web.generic_string(), rules);

    // Try the requested port, or else the first free one starting at 8080.
    std::unique_ptr<bj::HttpServer> server;
    std::string err;
    const int firstPort = port ? port : 8080;
    const int lastPort = port ? port : 8099;
    for (int p = firstPort; p <= lastPort && !server; ++p) {
        auto candidate = std::make_unique<bj::HttpServer>(p, [&api](const bj::Request& r) { return api.handle(r); });
        if (candidate->listen(err)) server = std::move(candidate);
    }
    if (!server) {
        reportError(err);
        return 1;
    }

    const std::string url = "http://localhost:" + std::to_string(server->port()) + "/";

#ifdef _WIN32
    if (mode == Mode::Window) {
        std::thread([&server] { server->serve(); }).detach();
        std::wstring windowError;
        if (bj::runGameWindow(std::wstring(url.begin(), url.end()), windowError)) std::_Exit(0);

        // WebView2 is unavailable: fall back to the browser and keep the server alive until dismissed.
        openInBrowser(url);
        MessageBoxW(nullptr,
                    (L"The built-in window could not start (" + windowError +
                     L").\n\nBlackjack is open in your web browser instead.\nClick OK to quit the game.").c_str(),
                    L"Royale Casino", MB_OK | MB_ICONINFORMATION);
        std::_Exit(0);
    }
#else
    if (mode == Mode::Window) mode = Mode::Browser;
#endif

    std::cout << "Blackjack is running at " << url << "\nServing " << web.string() << "\nPress Ctrl+C to quit.\n";
    std::cout.flush();
    if (mode == Mode::Browser) openInBrowser(url);
    server->serve();
    return 0;
}
