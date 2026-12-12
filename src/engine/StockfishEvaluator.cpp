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

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include "core/Log.h"
#include "engine/StockfishEvaluator.h"
#include "engine/UciInfo.h"

namespace
{
    // The engine says "bestmove e2e4 ponder e7e5". The move is the second word. "(none)" means that there is no move.
    std::string BestMoveOf(const std::string& t_line)
    {
        constexpr std::string_view PREFIX{ "bestmove " };
        const std::size_t start{ PREFIX.size() };
        const std::size_t end{ t_line.find(' ', start) };
        const std::string word{ t_line.substr(start, end == std::string::npos ? std::string::npos : end - start) };

        return word == "(none)" || !sg::chess::core::Move::FromUci(word) ? std::string{} : word;
    }

    // The second field of a FEN says whose turn it is.
    bool IsWhiteToMove(const std::string& t_fen)
    {
        const std::size_t space{ t_fen.find(' ') };

        return space != std::string::npos && space + 1 < t_fen.size() && t_fen[space + 1] == 'w';
    }
} // namespace

//-------------------------------------------------
// Ctors. / Dtor.
//-------------------------------------------------

sg::chess::engine::StockfishEvaluator::StockfishEvaluator(const std::string& t_executable)
    : m_engine(t_executable)
{
    m_engine.Send("ucinewgame");
}

//-------------------------------------------------
// PositionEvaluator
//-------------------------------------------------

std::string sg::chess::engine::StockfishEvaluator::Name() const
{
    return m_engine.Name();
}

sg::chess::core::EvaluationResult sg::chess::engine::StockfishEvaluator::Evaluate(const std::string& t_fen,
                                                                                  const int t_depth,
                                                                                  const std::atomic<bool>* t_cancel)
{
    sg::chess::core::EvaluationResult result;

    if (t_cancel != nullptr && t_cancel->load())
    {
        result.cancelled = true;

        return result;
    }

    if (m_failed)
    {
        result.error = "The engine is not running any more";

        return result;
    }

    try
    {
        m_engine.Send("position fen " + t_fen);
        m_engine.Send("go depth " + std::to_string(t_depth));
    }
    catch (const std::runtime_error&)
    {
        sg::chess::core::Log::Warn("Evaluator: cannot write to the engine '{}', it is not running any more",
                                   m_engine.Name());
        m_failed = true;
        result.error = "Cannot write to the engine";

        return result;
    }

    // The engine sends a line for every depth that it has finished, and "bestmove" at the end. The last line of the
    // best variation is the result. After "stop", it still answers with "bestmove": that must be read, so that the
    // next search does not see the old lines.
    std::optional<AnalysisLine> last;
    bool stopped{ false };
    std::string line;

    while (m_engine.ReadLine(line))
    {
        if (!stopped && t_cancel != nullptr && t_cancel->load())
        {
            try
            {
                m_engine.Send("stop");
            }
            catch (const std::runtime_error&)
            {
                sg::chess::core::Log::Warn("Evaluator: cannot write to the engine '{}', it is not running any more",
                                           m_engine.Name());
                m_failed = true;
                result.error = "Cannot write to the engine";

                return result;
            }

            stopped = true;
        }

        if (line.starts_with("bestmove"))
        {
            if (stopped)
            {
                result.cancelled = true;

                return result;
            }

            if (!last)
            {
                sg::chess::core::Log::Warn("Evaluator: the engine sent no evaluation for {}", t_fen);
                result.error = "The engine sent no evaluation";

                return result;
            }

            // The score is from the point of view of the side to move. The analysis uses White's point of view.
            result.eval = sg::chess::core::PositionEval{ last->score.FromSideToMove(IsWhiteToMove(t_fen)),
                                                         BestMoveOf(line),
                                                         last->depth };

            return result;
        }

        if (auto parsed{ parse_info_line(line) }; parsed && parsed->multipv == 1)
        {
            last = std::move(parsed);
        }
    }

    sg::chess::core::Log::Warn("Evaluator: the engine '{}' stopped while it was working on {}", m_engine.Name(), t_fen);
    m_failed = true;
    result.error = "The engine has stopped";

    return result;
}
