// This file is part of the SharpBlunder project.
//
// Copyright (c) 2026 stwe <https://github.com/stwe/SharpBlunder>
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.

#include <cerrno>
#include <condition_variable>
#include <fcntl.h>
#include <mutex>
#include <signal.h>
#include <stdexcept>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include "core/Log.h"
#include "engine/Engine.h"

namespace
{
    void CloseIfOpen(int& t_fd) noexcept
    {
        if (t_fd >= 0)
        {
            close(t_fd);
            t_fd = -1;
        }
    }

    // Ends the engine process if the handshake takes too long (a program that is no UCI engine, but waits for input).
    // The process ends, its pipe closes, and the reading in the handshake fails like for any other engine that is gone.
    // The engine has a process group of its own (see the constructor), and all of it is ended: a script that has
    // started another program would keep the pipe open otherwise.
    // The destructor stops the watch. The process is not collected (waitpid) before that, so its id stays valid.
    class HandshakeWatchdog
    {
    public:
        HandshakeWatchdog(const pid_t t_pid, const std::chrono::milliseconds t_timeout)
            : m_thread(
                  [this, t_pid, t_timeout]()
                  {
                      std::unique_lock lock{ m_mutex };

                      if (!m_cv.wait_for(lock, t_timeout, [this]() { return m_done; }))
                      {
                          kill(-t_pid, SIGKILL);
                      }
                  })
        {
        }

        HandshakeWatchdog(const HandshakeWatchdog&) = delete;
        HandshakeWatchdog& operator=(const HandshakeWatchdog&) = delete;

        ~HandshakeWatchdog()
        {
            {
                const std::lock_guard lock{ m_mutex };
                m_done = true;
            }

            m_cv.notify_all();
            m_thread.join();
        }

    private:
        std::mutex m_mutex;
        std::condition_variable m_cv;
        bool m_done{ false };
        std::thread m_thread; // last: it uses the members above
    };
}

//-------------------------------------------------
// Ctors. / Dtor.
//-------------------------------------------------

sg::chess::engine::Engine::Engine(const std::string& t_executable, const bool t_tryDefaultPlaces,
                                  const std::chrono::milliseconds t_handshakeTimeout)
{
    // O_CLOEXEC: the pipe ends are closed automatically in the engine process after exec.
    int toEngine[2]{ -1, -1 };
    int fromEngine[2]{ -1, -1 };

    if (pipe2(toEngine, O_CLOEXEC) != 0 || pipe2(fromEngine, O_CLOEXEC) != 0)
    {
        CloseIfOpen(toEngine[0]);
        CloseIfOpen(toEngine[1]);
        CloseIfOpen(fromEngine[0]);
        CloseIfOpen(fromEngine[1]);

        throw std::runtime_error("Cannot create pipes for the engine");
    }

    m_pid = fork();
    if (m_pid < 0)
    {
        CloseIfOpen(toEngine[0]);
        CloseIfOpen(toEngine[1]);
        CloseIfOpen(fromEngine[0]);
        CloseIfOpen(fromEngine[1]);

        throw std::runtime_error("Cannot start a process for the engine");
    }

    if (m_pid == 0)
    {
        // Child: a process group of its own, so that the watchdog can end the engine and what it has started.
        // Then connect the pipes to stdin and stdout, and become the engine.
        setpgid(0, 0);
        dup2(toEngine[0], STDIN_FILENO);
        dup2(fromEngine[1], STDOUT_FILENO);

        execlp(t_executable.c_str(), t_executable.c_str(), static_cast<char*>(nullptr));

        if (t_tryDefaultPlaces)
        {
            // Debian/Ubuntu: the package installs Stockfish to /usr/games, which is not in every PATH.
            execl("/usr/games/stockfish", "stockfish", static_cast<char*>(nullptr));
        }

        _exit(127); // neither worked
    }

    // Parent
    close(toEngine[0]);
    close(fromEngine[1]);

    m_writeFd = toEngine[1];
    m_reader = fdopen(fromEngine[0], "r");
    if (m_reader == nullptr)
    {
        close(fromEngine[0]);
        Shutdown();

        throw std::runtime_error("Cannot read from the engine");
    }

    // If the engine could not be started, the pipe is closed right away and the handshake fails.
    try
    {
        const HandshakeWatchdog watchdog{ m_pid, t_handshakeTimeout };

        Send("uci");

        // The engine says who it is before "uciok": "id name Stockfish 16".
        for (const std::string& line : ReadUntil("uciok"))
        {
            if (line.starts_with("id name "))
            {
                m_name = line.substr(std::string_view{ "id name " }.size());
            }
        }

        core::Log::Debug("Engine: '{}' started as '{}' (process {})", t_executable, m_name, m_pid);
    }
    catch (const std::exception& e)
    {
        core::Log::Warn("Engine: '{}' cannot be started as a chess engine: {}", t_executable, e.what());

        Shutdown();

        throw std::runtime_error("Cannot start Stockfish ('" + t_executable +
                                 "'). Is it installed? (Arch/CachyOS: sudo pacman -S stockfish, "
                                 "Debian/Ubuntu: sudo apt install stockfish)");
    }
}

sg::chess::engine::Engine::~Engine() noexcept
{
    Shutdown();
}

//-------------------------------------------------
// Communication
//-------------------------------------------------

void sg::chess::engine::Engine::Send(const std::string_view t_command) const
{
    core::Log::Trace("Engine: > {}", t_command);

    std::string line{ t_command };
    line += '\n';

    const char* data{ line.data() };
    std::size_t remaining{ line.size() };

    while (remaining > 0)
    {
        const ssize_t written{ write(m_writeFd, data, remaining) };
        if (written < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }

            core::Log::Debug("Engine: cannot write to the process {}", m_pid);

            throw std::runtime_error("Cannot write to the engine");
        }

        data += written;
        remaining -= static_cast<std::size_t>(written);
    }
}

std::vector<std::string> sg::chess::engine::Engine::ReadUntil(const std::string_view t_prefix)
{
    std::vector<std::string> lines;
    std::string line;

    while (ReadLine(line))
    {
        const bool done{ line.starts_with(t_prefix) };
        lines.push_back(line);

        if (done)
        {
            return lines;
        }
    }

    core::Log::Debug("Engine: the process {} ended while the program waited for \"{}\"", m_pid, t_prefix);

    throw std::runtime_error("The engine ended unexpectedly");
}

bool sg::chess::engine::Engine::ReadLine(std::string& t_line) const
{
    t_line.clear();

    char chunk[512];
    while (fgets(chunk, sizeof chunk, m_reader) != nullptr)
    {
        t_line += chunk;

        if (t_line.back() == '\n')
        {
            while (!t_line.empty() && (t_line.back() == '\n' || t_line.back() == '\r'))
            {
                t_line.pop_back();
            }

            core::Log::Trace("Engine: < {}", t_line);

            return true;
        }
    }

    return false;
}

//-------------------------------------------------
// Shutdown
//-------------------------------------------------

void sg::chess::engine::Engine::Terminate() noexcept
{
    if (m_pid > 0)
    {
        core::Log::Debug("Engine: ending the process {}", m_pid);

        [[maybe_unused]] const ssize_t written{ write(m_writeFd, "quit\n", 5) };

        CloseIfOpen(m_writeFd);
        kill(m_pid, SIGTERM);
        waitpid(m_pid, nullptr, 0);
        m_pid = -1;
    }

    CloseIfOpen(m_writeFd);
}

//-------------------------------------------------
// Helper
//-------------------------------------------------

void sg::chess::engine::Engine::Shutdown() noexcept
{
    Terminate();

    if (m_reader != nullptr)
    {
        fclose(m_reader);
        m_reader = nullptr;
    }
}
