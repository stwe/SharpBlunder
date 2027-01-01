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

#include <imgui.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <ctime>
#include <format>
#include <string_view>
#include <utility>
#include "core/Assessment.h"
#include "core/ChessComParser.h"
#include "core/GameAnalysis.h"
#include "core/FileBrowser.h"
#include "core/GameImport.h"
#include "core/I18n.h"
#include "core/Util.h"
#include "ui/Icons.h"
#include "ui/Layout.h"
#include "ui/screens/MyGamesScreen.h"

namespace
{
    constexpr ImGuiWindowFlags WINDOW_FLAGS{ ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize
                                             | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse
                                             | ImGuiWindowFlags_NoSavedSettings };

    // Layout of the page, in pixels.
    constexpr float WINDOW_PADDING{ 20.0f };
    constexpr float USERNAME_WIDTH{ 240.0f };
    constexpr float PERIOD_WIDTH{ 170.0f };
    constexpr float BUTTON_WIDTH{ 130.0f };
    constexpr float SEARCH_WIDTH{ 260.0f };
    constexpr float DISC_RADIUS{ 6.0f };

    // The colors of the result column. They are used as a light tint of the cell and as the color of the text.
    constexpr ImVec4 WIN_COLOR{ 0.40f, 0.78f, 0.50f, 1.0f };
    constexpr ImVec4 LOSS_COLOR{ 0.92f, 0.45f, 0.45f, 1.0f };
    constexpr ImVec4 DRAW_COLOR{ 0.72f, 0.72f, 0.76f, 1.0f };
    constexpr ImVec4 ERROR_COLOR{ 1.0f, 0.4f, 0.4f, 1.0f };
    constexpr float TINT_ALPHA{ 0.16f };

    // The columns of the table.
    constexpr int COLUMN_COUNT{ 10 };
    constexpr float RESULT_WIDTH{ 96.0f };
    constexpr float COLOR_WIDTH{ 66.0f };
    constexpr float TIME_WIDTH{ 64.0f };
    constexpr float ACCURACY_WIDTH{ 100.0f };
    constexpr float OWN_ACCURACY_WIDTH{ 130.0f };
    constexpr float MOVES_WIDTH{ 66.0f };
    constexpr float DATE_WIDTH{ 92.0f };
    constexpr float ACTION_WIDTH{ 36.0f };

    // The texts of the tabs. They are marked here and translated when they are drawn.
    struct TabText
    {
        std::string_view timeClass;
        const char* label;
    };

    constexpr std::array<TabText, 4> TABS{ { { "bullet", sg::chess::core::tr_noop("Bullet") },
                                             { "blitz", sg::chess::core::tr_noop("Blitz") },
                                             { "rapid", sg::chess::core::tr_noop("Rapid") },
                                             { "daily", sg::chess::core::tr_noop("Daily") } } };

    // The text of a period in the choice list.
    const char* PeriodText(const sg::chess::core::Period t_period)
    {
        switch (t_period)
        {
        case sg::chess::core::Period::DAYS_7:
            return sg::chess::core::tr("Last 7 days");
        case sg::chess::core::Period::DAYS_30:
            return sg::chess::core::tr("Last 30 days");
        case sg::chess::core::Period::DAYS_90:
            return sg::chess::core::tr("Last 90 days");
        case sg::chess::core::Period::YEAR:
            return sg::chess::core::tr("Last year");
        case sg::chess::core::Period::ALL:
            return sg::chess::core::tr("All games");
        }

        return "";
    }

    ImVec4 OutcomeColor(const sg::chess::core::Outcome t_outcome)
    {
        switch (t_outcome)
        {
        case sg::chess::core::Outcome::WIN:
            return WIN_COLOR;
        case sg::chess::core::Outcome::LOSS:
            return LOSS_COLOR;
        default:
            return DRAW_COLOR;
        }
    }

    const char* OutcomeText(const sg::chess::core::Outcome t_outcome)
    {
        switch (t_outcome)
        {
        case sg::chess::core::Outcome::WIN:
            return sg::chess::core::tr("Win");
        case sg::chess::core::Outcome::LOSS:
            return sg::chess::core::tr("Loss");
        case sg::chess::core::Outcome::DRAW:
            return sg::chess::core::tr("Draw");
        default:
            return "-";
        }
    }

    // What the user has to read when a fetch has gone wrong.
    std::string ErrorText(const sg::chess::net::FetchError t_error, const bool t_hasGames)
    {
        switch (t_error)
        {
        case sg::chess::net::FetchError::INVALID_USERNAME:
            return sg::chess::core::tr("This is not a possible user name on chess.com.");
        case sg::chess::net::FetchError::USER_NOT_FOUND:
            return sg::chess::core::tr("chess.com does not know a user with this name.");
        case sg::chess::net::FetchError::RATE_LIMITED:
            return sg::chess::core::tr("chess.com says that there are too many requests. Please try again in a few "
                                       "minutes.");
        case sg::chess::net::FetchError::NETWORK:
            return t_hasGames ? sg::chess::core::tr("There is no connection to chess.com. Games that were saved are "
                                                    "shown.")
                              : sg::chess::core::tr("There is no connection to chess.com.");
        case sg::chess::net::FetchError::FORBIDDEN:
            return sg::chess::core::tr("chess.com blocks the request of this program. Download your games in the "
                                       "browser and use \"Import file\" or \"Paste\".");
        case sg::chess::net::FetchError::SERVER:
            return sg::chess::core::tr("chess.com has answered with an error.");
        case sg::chess::net::FetchError::BAD_RESPONSE:
            return sg::chess::core::tr("The answer of chess.com could not be read.");
        case sg::chess::net::FetchError::CANCELLED:
            return sg::chess::core::tr("Stopped.");
        default:
            return {};
        }
    }

    // The accuracy of one side as a text, or "-" if there is none.
    std::string AccuracyText(const std::optional<double>& t_value)
    {
        if (!t_value)
        {
            return "-";
        }

        return std::format("{:.1f}", *t_value);
    }
} // namespace

//-------------------------------------------------
// Ctors. / Dtor.
//-------------------------------------------------

sg::chess::ui::MyGamesScreen::MyGamesScreen(sg::chess::core::Settings& t_settings,
                                            sg::chess::net::GamesSyncer& t_syncer,
                                            OpenFunction t_open, ApplyFunction t_apply, std::filesystem::path t_analysisDir)
    : m_analysisDir(std::move(t_analysisDir))
    , m_settings(t_settings)
    , m_syncer(t_syncer)
    , m_open(std::move(t_open))
    , m_apply(std::move(t_apply))
{
    std::strncpy(m_username.data(), m_settings.accounts.chesscom.username.c_str(), m_username.size() - 1);
    m_since = sg::chess::core::period_start(m_settings.accounts.chesscom.period, std::time(nullptr));
    m_filter.since = m_since;
}

//-------------------------------------------------
// Screen
//-------------------------------------------------

std::string_view sg::chess::ui::MyGamesScreen::Title() const noexcept
{
    return sg::chess::core::tr("My Games");
}

void sg::chess::ui::MyGamesScreen::OnEnter()
{
    // Once per session the games of the default user are fetched without a click: this page is made for them.
    if (m_firstEnter)
    {
        m_firstEnter = false;

        if (sg::chess::core::is_valid_chesscom_username(m_username.data()))
        {
            StartSync(true);
        }
    }

    // A game may have been analyzed since the page was left.
    ReadAnalyses();
}

void sg::chess::ui::MyGamesScreen::ReadAnalyses()
{
    for (sg::chess::core::GameSummary& game : m_games)
    {
        const std::filesystem::path path{ sg::chess::core::analysis_path(m_analysisDir, game.source, game.id) };
        std::error_code ec;

        if (path.empty() || !std::filesystem::exists(path, ec))
        {
            game.analyzed = false;
            game.ownWhiteAccuracy.reset();
            game.ownBlackAccuracy.reset();

            continue;
        }

        // A file is read once: the list can be long.
        if (game.analyzed)
        {
            continue;
        }

        if (const auto analysis{ sg::chess::core::load_analysis(path) })
        {
            const bool blackStarts{ analysis->startFen.find(" b ") != std::string::npos };
            const auto assessment{ sg::chess::core::assess_game(
                analysis->Scores(), blackStarts ? sg::chess::core::Color::BLACK : sg::chess::core::Color::WHITE) };
            game.analyzed = true;
            game.ownWhiteAccuracy = assessment.white.accuracy;
            game.ownBlackAccuracy = assessment.black.accuracy;
        }
    }

    m_visibleOutdated = true;
}

void sg::chess::ui::MyGamesScreen::Update(const sf::Time)
{
    if (auto result{ m_syncer.TakeResult() })
    {
        OnResult(std::move(*result));
    }

    // The game is handed over here and not while the table is drawn: the page is changed by this call.
    if (m_analyze)
    {
        const std::size_t index{ *m_analyze };
        m_analyze.reset();

        if (index < m_games.size() && m_open)
        {
            // The analysis may be made or made again now: its file is read again on the way back.
            m_games[index].analyzed = false;
            m_open(m_games[index]);
        }
    }
}

void sg::chess::ui::MyGamesScreen::DrawGui()
{
    const ImVec2 displaySize{ ImGui::GetIO().DisplaySize };

    // The page stands a little off the edges of the window, like the side panel of the analysis page.
    ImGui::SetNextWindowPos({ NAVIGATION_WIDTH + PAGE_MARGIN_SIDE, PAGE_MARGIN_TOP });
    ImGui::SetNextWindowSize({ displaySize.x - NAVIGATION_WIDTH - 2.0f * PAGE_MARGIN_SIDE,
                               displaySize.y - PAGE_MARGIN_TOP - PAGE_MARGIN_BOTTOM });

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(WINDOW_PADDING, WINDOW_PADDING));
    const bool open{ ImGui::Begin("##content", nullptr, WINDOW_FLAGS) };
    ImGui::PopStyleVar();

    if (open)
    {
        DrawTop();

        if (DrawFilter())
        {
            m_visibleOutdated = true;
        }

        DrawTable();
    }

    ImGui::End();
}

//-------------------------------------------------
// Helper
//-------------------------------------------------

void sg::chess::ui::MyGamesScreen::Forget()
{
    if (m_syncer.IsRunning())
    {
        m_syncer.Cancel();
    }

    m_games.clear();
    m_visible.clear();
    m_visibleOutdated = true;
    m_analyze.reset();
    m_hasCover = false;
    m_firstEnter = true;
    m_loadedUser.clear();
    m_message.clear();
    m_messageIsError = false;

    // The name and the period are the ones of the settings again (they may have been reset).
    std::ranges::fill(m_username, '\0');
    std::strncpy(m_username.data(), m_settings.accounts.chesscom.username.c_str(), m_username.size() - 1);
    m_since = sg::chess::core::period_start(m_settings.accounts.chesscom.period, std::time(nullptr));
    m_filter.since = m_since;
    m_filter.timeClass.clear();
    m_filter.text.clear();
    std::ranges::fill(m_search, '\0');
}

void sg::chess::ui::MyGamesScreen::StartSync(const bool t_cacheOnly)
{
    const std::string name{ m_username.data() };

    if (!sg::chess::core::is_valid_chesscom_username(name))
    {
        m_message = ErrorText(sg::chess::net::FetchError::INVALID_USERNAME, false);
        m_messageIsError = true;

        return;
    }

    // The start is the one of today, so a page that stays open for days does not drift.
    const std::int64_t since{ sg::chess::core::period_start(m_settings.accounts.chesscom.period, std::time(nullptr)) };

    if (m_syncer.Start(name, since, false, t_cacheOnly))
    {
        // The games of another user are not the ones that were fetched before.
        if (name != m_loadedUser)
        {
            m_hasCover = false;
        }

        m_loadedUser = name;
        m_readingSaved = t_cacheOnly;
        m_pendingSince = since;
        m_since = since;
        m_filter.since = since;
        m_message.clear();
        m_messageIsError = false;
    }
}

void sg::chess::ui::MyGamesScreen::ChoosePeriod(const sg::chess::core::Period t_period)
{
    m_settings.accounts.chesscom.period = t_period;
    m_since = sg::chess::core::period_start(t_period, std::time(nullptr));
    m_filter.since = m_since;

    if (const auto problem{ m_apply ? m_apply() : std::nullopt })
    {
        m_message = sg::chess::core::tr_format("The settings could not be saved: {}", *problem);
        m_messageIsError = true;
    }

    // Nothing was read for this user yet, or the games do not reach back far enough: read more of the saved ones.
    // chess.com is only asked by the button.
    const bool reaches{ m_hasCover && m_loadedUser == std::string{ m_username.data() }
                        && (m_coveredSince == 0 || (m_since != 0 && m_since >= m_coveredSince)) };

    if (!reaches && sg::chess::core::is_valid_chesscom_username(m_username.data()))
    {
        StartSync(true);
    }
}

void sg::chess::ui::MyGamesScreen::Import(const std::vector<std::string>& t_texts)
{
    const std::string name{ m_username.data() };
    m_messageIsError = true;

    // The name tells which side the user played.
    if (name.empty())
    {
        m_message = sg::chess::core::tr("Type your name at chess.com first, then import again.");

        return;
    }

    if (!sg::chess::core::is_valid_chesscom_username(name))
    {
        m_message = ErrorText(sg::chess::net::FetchError::INVALID_USERNAME, false);

        return;
    }

    std::string user{ name };
    std::ranges::transform(user, user.begin(),
                           [](const unsigned char t_c) { return static_cast<char>(std::tolower(t_c)); });

    std::size_t count{ 0 };

    // A text without games is left out, the others are imported all the same.
    for (const std::string& text : t_texts)
    {
        const std::size_t games{ sg::chess::core::parse_import(text, name).games.size() };

        if (games == 0)
        {
            continue;
        }

        if (!sg::chess::core::store_import(sg::chess::core::data_dir() / "chesscom" / user, text))
        {
            m_message = sg::chess::core::tr("The games could not be saved.");

            return;
        }

        count += games;
    }

    if (count == 0)
    {
        m_message = sg::chess::core::tr("No games were found. PGN and the JSON of a month of chess.com can be read.");

        return;
    }

    m_importNote = sg::chess::core::tr_format("{} games imported. Games before the chosen period are not shown.",
                                              count);
    StartSync(true);
}

void sg::chess::ui::MyGamesScreen::OnResult(sg::chess::net::FetchResult t_result)
{
    switch (t_result.error)
    {
    case sg::chess::net::FetchError::NONE:
        m_games = std::move(t_result.games);
        break;
    case sg::chess::net::FetchError::USER_NOT_FOUND:
    case sg::chess::net::FetchError::INVALID_USERNAME:
        // Nobody of this name: there are no games to show.
        m_games.clear();
        break;
    case sg::chess::net::FetchError::CANCELLED:
        // What the user stopped has only some of the months. The list from before stays.
        break;
    default:
        // The network or the server has failed. What the cache has is better than nothing.
        if (!t_result.games.empty())
        {
            m_games = std::move(t_result.games);
        }

        break;
    }

    if (t_result.error == sg::chess::net::FetchError::NONE)
    {
        m_hasCover = true;
        m_coveredSince = m_pendingSince;
    }

    ReadAnalyses();
    m_visibleOutdated = true;
    m_analyze.reset();

    if (t_result.error != sg::chess::net::FetchError::NONE)
    {
        m_message = ErrorText(t_result.error, !m_games.empty());
        m_messageIsError = t_result.error != sg::chess::net::FetchError::CANCELLED;

        return;
    }

    // The number of games is next to the search field. Here is only what is missing from the list.
    m_message = std::exchange(m_importNote, {});

    if (m_message.empty() && t_result.skippedVariants > 0)
    {
        m_message = sg::chess::core::tr_format("{} games of other variants, e.g. Chess960, are not shown.",
                                               t_result.skippedVariants);
    }

    m_messageIsError = false;
}

void sg::chess::ui::MyGamesScreen::DrawTop()
{
    ImGui::SeparatorText(sg::chess::core::tr("My Games"));

    const bool running{ m_syncer.IsRunning() };
    std::optional<sg::chess::core::Period> chosen;
    bool entered{ false };

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(sg::chess::core::tr("Chess.com username"));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(USERNAME_WIDTH);

    ImGui::BeginDisabled(running);

    entered = ImGui::InputText("##username", m_username.data(), m_username.size(),
                               ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue);
    // Enter shows the saved games of the name. chess.com is only asked by the button.
    if (ImGui::IsItemEdited())
    {
        m_message.clear();
    }

    // How far back the list reaches. The games of the period are fetched, a shorter one is only shown.
    ImGui::SameLine();
    ImGui::SetNextItemWidth(PERIOD_WIDTH);

    const sg::chess::core::Period current{ m_settings.accounts.chesscom.period };

    if (ImGui::BeginCombo("##period", PeriodText(current)))
    {
        for (const sg::chess::core::Period period : sg::chess::core::ALL_PERIODS)
        {
            if (ImGui::Selectable(PeriodText(period), period == current))
            {
                chosen = period;
            }

            if (period == current)
            {
                ImGui::SetItemDefaultFocus();
            }
        }

        ImGui::EndCombo();
    }

    ImGui::EndDisabled();

    // "Load" asks chess.com. While that runs it is "Cancel".
    ImGui::SameLine();

    if (running)
    {
        if (ImGui::Button(sg::chess::core::tr("Cancel"), ImVec2(BUTTON_WIDTH, 0.0f)))
        {
            m_syncer.Cancel();
        }
    }
    else
    {
        if (ImGui::Button(sg::chess::core::tr("Load"), ImVec2(BUTTON_WIDTH, 0.0f)))
        {
            StartSync(false);
        }

        ImGui::SetItemTooltip("%s", sg::chess::core::tr("Asks chess.com for the games of the chosen period."));

        ImGui::SameLine();

        if (ImGui::Button(sg::chess::core::tr("Import file")))
        {
            const std::filesystem::path home{ sg::chess::core::home_folder() };
            m_fileDialog.Open(sg::chess::core::home_subfolder(home, "Downloads").value_or(home), { ".pgn", ".json" }, true);
        }

        ImGui::SetItemTooltip("%s", sg::chess::core::tr("Reads a PGN file or the saved JSON of a month."));

        ImGui::SameLine();

        if (ImGui::Button(sg::chess::core::tr("Paste")))
        {
            const char* text{ ImGui::GetClipboardText() };
            Import({ text != nullptr ? text : "" });
        }

        ImGui::SetItemTooltip("%s", sg::chess::core::tr("Takes PGN or the JSON of a month from the clipboard."));

        if (entered)
        {
            StartSync(true);
        }
    }

    if (m_fileDialog.Draw())
    {
        std::vector<std::string> texts;
        bool failed{ false };

        for (const std::filesystem::path& file : m_fileDialog.Files())
        {
            if (auto text{ sg::chess::core::read_import_file(file) })
            {
                texts.push_back(std::move(*text));
            }
            else
            {
                failed = true;
            }
        }

        if (!texts.empty())
        {
            Import(texts);
        }

        if (failed)
        {
            m_importNote.clear();
            m_message = sg::chess::core::tr("The file could not be read.");
            m_messageIsError = true;
        }
    }

    if (chosen && *chosen != current)
    {
        ChoosePeriod(*chosen);
    }

    // Another name for this session is only typed. To make it the default, the user says so.
    if (!running)
    {
        const std::string name{ m_username.data() };

        if (name != m_settings.accounts.chesscom.username && sg::chess::core::is_valid_chesscom_username(name))
        {
            // In a narrow window the button goes to the next line instead of being cut off.
            const float width{ ImGui::CalcTextSize(sg::chess::core::tr("Use as default")).x
                               + 2.0f * ImGui::GetStyle().FramePadding.x };
            const float right{ ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x };

            if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + width <= right)
            {
                ImGui::SameLine();
            }

            if (ImGui::Button(sg::chess::core::tr("Use as default")))
            {
                m_settings.accounts.chesscom.username = name;

                if (const auto problem{ m_apply ? m_apply() : std::nullopt })
                {
                    m_message = sg::chess::core::tr_format("The settings could not be saved: {}", *problem);
                    m_messageIsError = true;
                }
            }
        }
    }

    // The line below: the progress while it runs, otherwise the message.
    if (running)
    {
        const sg::chess::net::FetchProgress progress{ m_syncer.Progress() };

        if (progress.total > 0)
        {
            const std::string text{ sg::chess::core::tr_format("Month {} of {} ({})",
                                                               std::min(progress.done + 1, progress.total),
                                                               progress.total, progress.month) };
            ImGui::TextDisabled("%s", text.c_str());
        }
        else
        {
            ImGui::TextDisabled("%s", m_readingSaved ? sg::chess::core::tr("Reading saved games ...")
                                                             : sg::chess::core::tr("Asking chess.com ..."));
        }
    }
    else if (!m_message.empty())
    {
        if (m_messageIsError)
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ERROR_COLOR);
            ImGui::TextWrapped("%s", m_message.c_str());
            ImGui::PopStyleColor();
        }
        else
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TextWrapped("%s", m_message.c_str());
            ImGui::PopStyleColor();
        }
    }

    ImGui::Spacing();
}

bool sg::chess::ui::MyGamesScreen::DrawFilter()
{
    bool changed{ false };
    std::string chosen;

    // One tab for "All" and one for each time class that there are games of.
    if (ImGui::BeginTabBar("##classes"))
    {
        if (ImGui::BeginTabItem(sg::chess::core::tr("All")))
        {
            ImGui::EndTabItem();
        }

        for (const std::string& timeClass : sg::chess::core::time_classes(m_games))
        {
            const auto tab{ std::ranges::find_if(
                TABS, [&](const TabText& t_tab) { return t_tab.timeClass == timeClass; }) };

            if (tab != TABS.end() && ImGui::BeginTabItem(sg::chess::core::tr(tab->label)))
            {
                chosen = timeClass;
                ImGui::EndTabItem();
            }
        }

        ImGui::EndTabBar();
    }

    if (chosen != m_filter.timeClass)
    {
        m_filter.timeClass = chosen;
        changed = true;
    }

    ImGui::SetNextItemWidth(SEARCH_WIDTH);
    ImGui::InputTextWithHint("##search", sg::chess::core::tr("Search opponent or opening"), m_search.data(),
                             m_search.size());

    if (m_filter.text != m_search.data())
    {
        m_filter.text = m_search.data();
        changed = true;
    }

    // How many games the list shows now. It is the count of the last frame, which is the same one unless a filter was
    // just changed.
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", sg::chess::core::tr_format("{} games", m_visible.size()).c_str());

    return changed;
}

void sg::chess::ui::MyGamesScreen::DrawTable()
{
    // A click on a header sorts by that column, a second click turns the order around, a third one removes it. With
    // the Ctrl key, more columns can be combined.
    constexpr ImGuiTableFlags flags{ ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH
                                     | ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingFixedFit
                                     | ImGuiTableFlags_Sortable | ImGuiTableFlags_SortMulti
                                     | ImGuiTableFlags_SortTristate };

    // Only when the list is up to date: for one frame after a change it is still the old one.
    if (m_visible.empty() && !m_visibleOutdated && m_filter == m_shownFilter && !m_syncer.IsRunning())
    {
        ImGui::Spacing();

        // Nothing fetched yet, or fetched but nothing inside the period or the filter.
        if (m_games.empty() && !m_hasCover)
        {
            ImGui::TextDisabled("%s", sg::chess::core::tr("No saved games. Type your name and press \"Load\", or import games."));
        }
        else
        {
            ImGui::TextDisabled("%s", sg::chess::core::tr("No games for this period and filter. Try a longer period."));
        }
    }

    if (!ImGui::BeginTable("##games", COLUMN_COUNT, flags, ImVec2(0.0f, 0.0f)))
    {
        return;
    }

    ImGui::TableSetupScrollFreeze(0, 1);
    // The ID of a column is the column of the list that it sorts by. The last column (the button) cannot be sorted.
    const auto column = [](const sg::chess::core::SortColumn t_column) { return static_cast<ImGuiID>(t_column); };
    constexpr ImGuiTableColumnFlags fixed{ ImGuiTableColumnFlags_WidthFixed };
    constexpr ImGuiTableColumnFlags stretch{ ImGuiTableColumnFlags_WidthStretch };

    ImGui::TableSetupColumn(sg::chess::core::tr("Result"), fixed, RESULT_WIDTH,
                            column(sg::chess::core::SortColumn::RESULT));
    ImGui::TableSetupColumn(sg::chess::core::tr("Color"), fixed, COLOR_WIDTH,
                            column(sg::chess::core::SortColumn::COLOR));
    ImGui::TableSetupColumn(sg::chess::core::tr("Opponent"), stretch, 1.0f,
                            column(sg::chess::core::SortColumn::OPPONENT));
    ImGui::TableSetupColumn(sg::chess::core::tr("Time"), fixed, TIME_WIDTH, column(sg::chess::core::SortColumn::TIME));
    // Both columns are the accuracy, by chess.com and by SharpBlunder. The names are not translated.
    ImGui::TableSetupColumn("chess.com", fixed, ACCURACY_WIDTH, column(sg::chess::core::SortColumn::ACCURACY));
    ImGui::TableSetupColumn("SharpBlunder", fixed, OWN_ACCURACY_WIDTH,
                            column(sg::chess::core::SortColumn::OWN_ACCURACY));
    ImGui::TableSetupColumn(sg::chess::core::tr("Moves"), fixed, MOVES_WIDTH,
                            column(sg::chess::core::SortColumn::MOVES));

    // The newest games are at the top at the start.
    ImGui::TableSetupColumn(sg::chess::core::tr("Date"),
                            fixed | ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_PreferSortDescending,
                            DATE_WIDTH, column(sg::chess::core::SortColumn::DATE));
    ImGui::TableSetupColumn(sg::chess::core::tr("Opening"), stretch, 1.5f,
                            column(sg::chess::core::SortColumn::OPENING));
    ImGui::TableSetupColumn("", fixed | ImGuiTableColumnFlags_NoResize | ImGuiTableColumnFlags_NoSort, ACTION_WIDTH);
    ImGui::TableHeadersRow();

    // The keys of the sorting come from the table after it was submitted. They are taken when they have changed.
    if (ImGuiTableSortSpecs* specs{ ImGui::TableGetSortSpecs() }; specs != nullptr && specs->SpecsDirty)
    {
        m_sort.clear();

        for (int i{ 0 }; i < specs->SpecsCount; ++i)
        {
            const ImGuiTableColumnSortSpecs& spec{ specs->Specs[i] };
            m_sort.push_back({ static_cast<sg::chess::core::SortColumn>(spec.ColumnUserID),
                               spec.SortDirection == ImGuiSortDirection_Ascending });
        }

        specs->SpecsDirty = false;
        m_visibleOutdated = true;
    }

    if (m_visibleOutdated || m_filter != m_shownFilter)
    {
        m_visible = sg::chess::core::filter_games(m_games, m_filter);
        sg::chess::core::sort_games(m_games, m_visible, m_sort);
        m_shownFilter = m_filter;
        m_visibleOutdated = false;
    }

    // TRANSLATORS: The order of the date on the list of games. YYYY is the year, MM the month and DD the day.
    const std::string dateFormat{ sg::chess::core::tr("YYYY-MM-DD") };

    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(m_visible.size()));

    while (clipper.Step())
    {
        for (int row{ clipper.DisplayStart }; row < clipper.DisplayEnd; ++row)
        {
            const std::size_t index{ m_visible[static_cast<std::size_t>(row)] };
            const sg::chess::core::GameSummary& game{ m_games[index] };

            ImGui::PushID(static_cast<int>(index));
            ImGui::TableNextRow();

            // Result: the cell is tinted, the text has the color. The reason is in the tooltip.
            ImGui::TableNextColumn();
            ImVec4 tint{ OutcomeColor(game.outcome) };
            tint.w = TINT_ALPHA;
            ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, ImGui::GetColorU32(tint));
            ImGui::TextColored(OutcomeColor(game.outcome), "%s", OutcomeText(game.outcome));

            if (ImGui::IsItemHovered() && !game.endReason.empty())
            {
                ImGui::SetTooltip("%s", sg::chess::core::describe_end_reason(game.endReason).c_str());
            }

            // The color that the user played: a disc, white or black.
            ImGui::TableNextColumn();
            {
                const ImVec2 position{ ImGui::GetCursorScreenPos() };
                const float height{ ImGui::GetTextLineHeight() };
                const ImVec2 center{ position.x + DISC_RADIUS + 2.0f, position.y + height / 2.0f };
                const bool white{ game.userColor == sg::chess::core::Color::WHITE };
                ImDrawList* list{ ImGui::GetWindowDrawList() };

                if (game.userColor)
                {
                    const ImU32 fill{ white ? IM_COL32(240, 240, 240, 255) : IM_COL32(20, 20, 20, 255) };
                    list->AddCircleFilled(center, DISC_RADIUS, fill);
                    list->AddCircle(center, DISC_RADIUS, IM_COL32(200, 200, 200, 255));
                }

                ImGui::Dummy(ImVec2(2.0f * DISC_RADIUS + 4.0f, height));
            }

            // The opponent, or both names if the user is not in the game.
            ImGui::TableNextColumn();

            if (game.userColor)
            {
                const bool userWhite{ *game.userColor == sg::chess::core::Color::WHITE };
                ImGui::Text("%s (%d)", (userWhite ? game.black : game.white).c_str(),
                            userWhite ? game.blackRating : game.whiteRating);
            }
            else
            {
                ImGui::Text("%s (%d) - %s (%d)", game.white.c_str(), game.whiteRating, game.black.c_str(),
                            game.blackRating);
            }

            ImGui::TableNextColumn();
            ImGui::TextUnformatted(sg::chess::core::short_time_control(game.timeControl).c_str());

            // The accuracy of the user first, then the one of the opponent.
            ImGui::TableNextColumn();
            const bool userBlack{ game.userColor == sg::chess::core::Color::BLACK };
            ImGui::TextUnformatted(
                (AccuracyText(userBlack ? game.blackAccuracy : game.whiteAccuracy) + " / "
                 + AccuracyText(userBlack ? game.whiteAccuracy : game.blackAccuracy))
                    .c_str());

            ImGui::TableNextColumn();
            ImGui::TextUnformatted(
                (AccuracyText(userBlack ? game.ownBlackAccuracy : game.ownWhiteAccuracy) + " / "
                 + AccuracyText(userBlack ? game.ownWhiteAccuracy : game.ownBlackAccuracy))
                    .c_str());

            ImGui::TableNextColumn();
            ImGui::Text("%d", game.moves);

            ImGui::TableNextColumn();
            ImGui::TextUnformatted(sg::chess::core::format_game_date(game.endTime, dateFormat).c_str());

            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", game.eco.c_str());
            ImGui::SameLine();
            ImGui::TextUnformatted(game.opening.c_str());

            if (ImGui::IsItemHovered() && !game.opening.empty())
            {
                ImGui::SetTooltip("%s", game.opening.c_str());
            }

            ImGui::TableNextColumn();

            // A magnifying glass, in the accent color if there is an analysis already.
            if (magnifier_button(game.analyzed, ImGui::GetFrameHeight(),
                                 game.analyzed ? sg::chess::core::tr("Show analysis")
                                               : sg::chess::core::tr("Analyze")))
            {
                m_analyze = index;
            }

            ImGui::PopID();
        }
    }

    ImGui::EndTable();
}
