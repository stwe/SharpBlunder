cmake_minimum_required(VERSION 3.22)

project(SharpBlunder LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# SFML 3.x
find_package(SFML 3 REQUIRED COMPONENTS Graphics Window System)

# Dear ImGui has no CMake support. FetchContent only downloads it, ImGui-SFML compiles it.
# Versions are pinned: ImGui-SFML 3.0 does not build with Dear ImGui 1.91.9 or newer.
FetchContent_Declare(imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG v1.91.8
        GIT_SHALLOW ON
)
FetchContent_MakeAvailable(imgui)
set(IMGUI_DIR ${imgui_SOURCE_DIR})

# SFML was found above. Without this, ImGui-SFML searches for it again, and for a static SFML
# when BUILD_SHARED_LIBS is not set, which fails with a system-wide (shared) SFML.
set(IMGUI_SFML_FIND_SFML OFF)
FetchContent_Declare(imgui-sfml
        GIT_REPOSITORY https://github.com/SFML/imgui-sfml.git
        GIT_TAG v3.0
        GIT_SHALLOW ON
)
FetchContent_MakeAvailable(imgui-sfml)

# JSON for the settings file (MIT). Its own tests and installation are not needed.
set(JSON_BuildTests OFF CACHE INTERNAL "")
set(JSON_Install OFF CACHE INTERNAL "")
FetchContent_Declare(json
        GIT_REPOSITORY https://github.com/nlohmann/json.git
        GIT_TAG v3.11.3
        GIT_SHALLOW ON
)
FetchContent_MakeAvailable(json)

# spdlog for the log file (MIT). It formats with std::format (C++20), so its own copy of fmt is not used. It is
# compiled as a static library. Its examples, tests and installation are not needed.
set(SPDLOG_USE_STD_FORMAT ON CACHE INTERNAL "")
set(SPDLOG_BUILD_EXAMPLE OFF CACHE INTERNAL "")
set(SPDLOG_BUILD_TESTS OFF CACHE INTERNAL "")
set(SPDLOG_BUILD_BENCH OFF CACHE INTERNAL "")
set(SPDLOG_INSTALL OFF CACHE INTERNAL "")
FetchContent_Declare(spdlog
        GIT_REPOSITORY https://github.com/gabime/spdlog.git
        GIT_TAG v1.15.3
        GIT_SHALLOW ON
)
FetchContent_MakeAvailable(spdlog)

# libcurl for HTTPS (SFML has no HTTPS). It has a license of its own, similar to MIT, and is linked dynamically.
find_package(CURL REQUIRED)
find_package(Threads REQUIRED)

# SB_DEBUG_BUILD is set in the Debug configuration (cmake -DCMAKE_BUILD_TYPE=Debug). It switches on the asserts and
# makes the log more talkative. It is set for all targets, the tests included, because each of them compiles the
# sources it needs itself. Without a build type, or in Release, it is not set.
add_compile_definitions($<$<CONFIG:Debug>:SB_DEBUG_BUILD>)

# The log and the assertions. Everything that logs or asserts links this, the tests included. spdlog is used inside
# of it only.
add_library(SharpBlunderLog STATIC
        src/core/Assert.cpp
        src/core/Log.cpp
)

target_include_directories(SharpBlunderLog PUBLIC src)
target_compile_options(SharpBlunderLog PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(SharpBlunderLog PUBLIC spdlog::spdlog Threads::Threads)

add_executable(SharpBlunder
        src/main.cpp

        src/core/AnalysisJob.cpp
        src/core/Assessment.cpp
        src/core/BoardTheme.cpp
        src/core/ChessComParser.cpp
        src/core/GameImport.cpp
        src/core/DataFiles.cpp
        src/core/DesktopOpen.cpp
        src/core/DrawRules.cpp
        src/core/FileBrowser.cpp
        src/core/GameAnalysis.cpp
        src/core/GameBaseline.cpp
        src/core/GameList.cpp
        src/core/GameState.cpp
        src/core/GameSummary.cpp
        src/core/I18n.cpp
        src/core/Material.cpp
        src/core/Move.cpp
        src/core/MoveQuality.cpp
        src/core/OpeningBook.cpp
        src/core/Period.cpp
        src/core/Pgn.cpp
        src/core/PgnTags.cpp
        src/core/Position.cpp
        src/core/PositionCheck.cpp
        src/core/Repertoire.cpp
        src/core/RepertoireDraft.cpp
        src/core/RepertoireStore.cpp
        src/core/ReviewLog.cpp
        src/core/San.cpp
        src/core/Scheduler.cpp
        src/core/Score.cpp
        src/core/Settings.cpp
        src/core/Square.cpp
        src/core/StudyImport.cpp
        src/core/TimeControl.cpp
        src/core/TrainingSession.cpp
        src/core/TutorText.cpp
        src/core/Util.cpp
        src/core/Uuid.cpp

        src/engine/AnalysisWorker.cpp
        src/engine/Analyzer.cpp
        src/engine/Engine.cpp
        src/engine/EngineCheck.cpp
        src/engine/StockfishEvaluator.cpp
        src/engine/StockfishRules.cpp
        src/engine/UciInfo.cpp

        src/net/ChessComClient.cpp
        src/net/CurlHttpClient.cpp
        src/net/GamesSyncer.cpp

        src/ui/App.cpp
        src/ui/AppDialogs.cpp
        src/ui/BoardHelpers.cpp
        src/ui/BoardView.cpp
        src/ui/EnginePanel.cpp
        src/ui/EngineSetup.cpp
        src/ui/EvalBar.cpp
        src/ui/FileDialog.cpp
        src/ui/GameBoard.cpp
        src/ui/GameDetails.cpp
        src/ui/GuiLayer.cpp
        src/ui/Icons.cpp
        src/ui/MoveInput.cpp
        src/ui/NotationPanel.cpp
        src/ui/PgnMenu.cpp
        src/ui/PlayerStrip.cpp
        src/ui/TutorPanel.cpp
        src/ui/NavigationBar.cpp
        src/ui/PieceSet.cpp
        src/ui/PracticeView.cpp
        src/ui/ScreenManager.cpp
        src/ui/Window.cpp

        src/ui/screens/AnalysisScreen.cpp
        src/ui/screens/GameAnalysisScreen.cpp
        src/ui/screens/MyGamesScreen.cpp
        src/ui/screens/PlaceholderScreen.cpp
        src/ui/screens/SettingsScreen.cpp
        src/ui/screens/TrainingScreen.cpp
)

# Includes are relative to src/, e.g. #include "ui/Window.h"
target_include_directories(SharpBlunder PRIVATE src)

# The program finds its images and fonts through this absolute path
# (fine for development; installing needs another solution).
target_compile_definitions(SharpBlunder PRIVATE
        SHARPBLUNDER_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
)

target_compile_options(SharpBlunder PRIVATE -Wall -Wextra -Wpedantic)

target_link_libraries(SharpBlunder PRIVATE
        SFML::Graphics
        SFML::Window
        SFML::System
        ImGui-SFML::ImGui-SFML
        nlohmann_json::nlohmann_json
        CURL::libcurl
        SharpBlunderLog
)

# Tests: they need neither a window nor Stockfish. Run them with "ctest" in the build directory.
enable_testing()

add_executable(SharpBlunderTests
        tests/UciInfoTests.cpp

        src/core/I18n.cpp
        src/core/Move.cpp
        src/core/MoveQuality.cpp
        src/core/Score.cpp
        src/core/Square.cpp
        src/core/Util.cpp

        src/engine/UciInfo.cpp
)

target_include_directories(SharpBlunderTests PRIVATE src tests)
target_compile_options(SharpBlunderTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(SharpBlunderTests PRIVATE SharpBlunderLog)

add_test(NAME UciInfoTests COMMAND SharpBlunderTests)

add_executable(OpeningBookTests
        tests/OpeningBookTests.cpp

        src/core/Move.cpp
        src/core/OpeningBook.cpp
        src/core/Position.cpp
        src/core/Square.cpp
        src/core/Util.cpp
)

target_include_directories(OpeningBookTests PRIVATE src tests)
target_compile_definitions(OpeningBookTests PRIVATE SHARPBLUNDER_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets")
target_compile_options(OpeningBookTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(OpeningBookTests PRIVATE SharpBlunderLog)

add_test(NAME OpeningBookTests COMMAND OpeningBookTests)

add_executable(GameStateTests
        tests/GameStateTests.cpp

        src/core/GameState.cpp
        src/core/Move.cpp
        src/core/Position.cpp
        src/core/San.cpp
        src/core/Square.cpp
        src/core/Util.cpp
)

target_include_directories(GameStateTests PRIVATE src tests)
target_compile_options(GameStateTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(GameStateTests PRIVATE SharpBlunderLog)

add_test(NAME GameStateTests COMMAND GameStateTests)

add_executable(SanTests
        tests/SanTests.cpp

        src/core/Move.cpp
        src/core/Position.cpp
        src/core/San.cpp
        src/core/Square.cpp
        src/core/Util.cpp
)

target_include_directories(SanTests PRIVATE src tests)
target_compile_options(SanTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(SanTests PRIVATE SharpBlunderLog)

add_test(NAME SanTests COMMAND SanTests)

add_executable(GameBaselineTests
        tests/GameBaselineTests.cpp

        src/core/GameBaseline.cpp
        src/core/GameState.cpp
        src/core/I18n.cpp
        src/core/Move.cpp
        src/core/Pgn.cpp
        src/core/Position.cpp
        src/core/PositionCheck.cpp
        src/core/San.cpp
        src/core/Square.cpp
        src/core/Util.cpp
)

target_include_directories(GameBaselineTests PRIVATE src tests)
target_compile_options(GameBaselineTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(GameBaselineTests PRIVATE SharpBlunderLog)

add_test(NAME GameBaselineTests COMMAND GameBaselineTests)

add_executable(DesktopOpenTests
        tests/DesktopOpenTests.cpp

        src/core/DesktopOpen.cpp
)

target_include_directories(DesktopOpenTests PRIVATE src tests)
target_compile_options(DesktopOpenTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(DesktopOpenTests PRIVATE SharpBlunderLog)

add_test(NAME DesktopOpenTests COMMAND DesktopOpenTests)

add_executable(PgnTests
        tests/PgnTests.cpp

        src/core/GameState.cpp
        src/core/I18n.cpp
        src/core/Move.cpp
        src/core/Pgn.cpp
        src/core/Position.cpp
        src/core/PositionCheck.cpp
        src/core/San.cpp
        src/core/Square.cpp
        src/core/Util.cpp
)

target_include_directories(PgnTests PRIVATE src tests)
target_compile_options(PgnTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(PgnTests PRIVATE SharpBlunderLog)

add_test(NAME PgnTests COMMAND PgnTests)

add_executable(PositionCheckTests
        tests/PositionCheckTests.cpp

        src/core/Move.cpp
        src/core/Position.cpp
        src/core/PositionCheck.cpp
        src/core/Square.cpp
        src/core/Util.cpp
)

target_include_directories(PositionCheckTests PRIVATE src tests)
target_compile_options(PositionCheckTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(PositionCheckTests PRIVATE SharpBlunderLog)

add_test(NAME PositionCheckTests COMMAND PositionCheckTests)

add_executable(MaterialTests
        tests/MaterialTests.cpp

        src/core/GameState.cpp
        src/core/Material.cpp
        src/core/Move.cpp
        src/core/Position.cpp
        src/core/San.cpp
        src/core/Square.cpp
        src/core/Util.cpp
)

target_include_directories(MaterialTests PRIVATE src tests)
target_compile_options(MaterialTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(MaterialTests PRIVATE SharpBlunderLog)

add_test(NAME MaterialTests COMMAND MaterialTests)

add_executable(TimeControlTests
        tests/TimeControlTests.cpp

        src/core/TimeControl.cpp
)

target_include_directories(TimeControlTests PRIVATE src tests)
target_compile_options(TimeControlTests PRIVATE -Wall -Wextra -Wpedantic)

add_test(NAME TimeControlTests COMMAND TimeControlTests)

add_executable(PgnTagsTests
        tests/PgnTagsTests.cpp

        src/core/GameState.cpp
        src/core/I18n.cpp
        src/core/Move.cpp
        src/core/OpeningBook.cpp
        src/core/Pgn.cpp
        src/core/PgnTags.cpp
        src/core/Position.cpp
        src/core/PositionCheck.cpp
        src/core/San.cpp
        src/core/Square.cpp
        src/core/Util.cpp
)

target_include_directories(PgnTagsTests PRIVATE src tests)
target_compile_options(PgnTagsTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(PgnTagsTests PRIVATE SharpBlunderLog)

add_test(NAME PgnTagsTests COMMAND PgnTagsTests)

add_executable(DrawRulesTests
        tests/DrawRulesTests.cpp

        src/core/DrawRules.cpp
        src/core/GameState.cpp
        src/core/I18n.cpp
        src/core/Move.cpp
        src/core/Position.cpp
        src/core/San.cpp
        src/core/Square.cpp
        src/core/Util.cpp
)

target_include_directories(DrawRulesTests PRIVATE src tests)
target_compile_options(DrawRulesTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(DrawRulesTests PRIVATE SharpBlunderLog)

add_test(NAME DrawRulesTests COMMAND DrawRulesTests)

add_executable(DataDirTests
        tests/DataDirTests.cpp

        src/core/Util.cpp
)

target_include_directories(DataDirTests PRIVATE src tests)
target_compile_options(DataDirTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(DataDirTests PRIVATE SharpBlunderLog)

add_test(NAME DataDirTests COMMAND DataDirTests)

add_executable(SettingsTests
        tests/SettingsTests.cpp

        src/core/Period.cpp
        src/core/BoardTheme.cpp
        src/core/Settings.cpp
        src/core/Util.cpp
        src/core/Uuid.cpp
)

target_include_directories(SettingsTests PRIVATE src tests)
target_compile_options(SettingsTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(SettingsTests PRIVATE nlohmann_json::nlohmann_json SharpBlunderLog)

add_test(NAME SettingsTests COMMAND SettingsTests)

add_executable(UuidTests
        tests/UuidTests.cpp

        src/core/Uuid.cpp
)

target_include_directories(UuidTests PRIVATE src tests)
target_compile_options(UuidTests PRIVATE -Wall -Wextra -Wpedantic)

add_test(NAME UuidTests COMMAND UuidTests)

add_executable(RepertoireTests
        tests/RepertoireTests.cpp

        src/core/Move.cpp
        src/core/Position.cpp
        src/core/Repertoire.cpp
        src/core/Square.cpp
        src/core/Util.cpp
        src/core/Uuid.cpp
)

target_include_directories(RepertoireTests PRIVATE src tests)
target_compile_options(RepertoireTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(RepertoireTests PRIVATE SharpBlunderLog)

add_test(NAME RepertoireTests COMMAND RepertoireTests)

add_executable(RepertoireDraftTests
        tests/RepertoireDraftTests.cpp

        src/core/Move.cpp
        src/core/Position.cpp
        src/core/Repertoire.cpp
        src/core/RepertoireDraft.cpp
        src/core/Square.cpp
        src/core/Util.cpp
        src/core/Uuid.cpp
)

target_include_directories(RepertoireDraftTests PRIVATE src tests)
target_compile_options(RepertoireDraftTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(RepertoireDraftTests PRIVATE SharpBlunderLog)

add_test(NAME RepertoireDraftTests COMMAND RepertoireDraftTests)

add_executable(TrainingSessionTests
        tests/TrainingSessionTests.cpp

        src/core/TrainingSession.cpp
)

target_include_directories(TrainingSessionTests PRIVATE src tests)
target_compile_options(TrainingSessionTests PRIVATE -Wall -Wextra -Wpedantic)

add_test(NAME TrainingSessionTests COMMAND TrainingSessionTests)

add_executable(RepertoireStoreTests
        tests/RepertoireStoreTests.cpp

        src/core/Move.cpp
        src/core/Position.cpp
        src/core/Repertoire.cpp
        src/core/RepertoireStore.cpp
        src/core/Square.cpp
        src/core/Util.cpp
        src/core/Uuid.cpp
)

target_include_directories(RepertoireStoreTests PRIVATE src tests)
target_compile_options(RepertoireStoreTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(RepertoireStoreTests PRIVATE nlohmann_json::nlohmann_json SharpBlunderLog)

add_test(NAME RepertoireStoreTests COMMAND RepertoireStoreTests)

add_executable(ReviewLogTests
        tests/ReviewLogTests.cpp

        src/core/Move.cpp
        src/core/Position.cpp
        src/core/Repertoire.cpp
        src/core/ReviewLog.cpp
        src/core/Square.cpp
        src/core/Util.cpp
        src/core/Uuid.cpp
)

target_include_directories(ReviewLogTests PRIVATE src tests)
target_compile_options(ReviewLogTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(ReviewLogTests PRIVATE nlohmann_json::nlohmann_json SharpBlunderLog)

add_test(NAME ReviewLogTests COMMAND ReviewLogTests)

add_executable(SchedulerTests
        tests/SchedulerTests.cpp

        src/core/Move.cpp
        src/core/Position.cpp
        src/core/Repertoire.cpp
        src/core/Scheduler.cpp
        src/core/Square.cpp
        src/core/Util.cpp
        src/core/Uuid.cpp
)

target_include_directories(SchedulerTests PRIVATE src tests)
target_compile_options(SchedulerTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(SchedulerTests PRIVATE SharpBlunderLog)

add_test(NAME SchedulerTests COMMAND SchedulerTests)

add_executable(StudyImportTests
        tests/StudyImportTests.cpp

        src/core/GameState.cpp
        src/core/I18n.cpp
        src/core/Move.cpp
        src/core/Pgn.cpp
        src/core/Position.cpp
        src/core/PositionCheck.cpp
        src/core/Repertoire.cpp
        src/core/San.cpp
        src/core/Square.cpp
        src/core/StudyImport.cpp
        src/core/Util.cpp
        src/core/Uuid.cpp
)

target_include_directories(StudyImportTests PRIVATE src tests)
target_compile_options(StudyImportTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(StudyImportTests PRIVATE SharpBlunderLog)

add_test(NAME StudyImportTests COMMAND StudyImportTests)

add_executable(RepertoireStockfishTests
        tests/RepertoireStockfishTests.cpp

        src/core/GameState.cpp
        src/core/I18n.cpp
        src/core/Move.cpp
        src/core/Pgn.cpp
        src/core/Position.cpp
        src/core/PositionCheck.cpp
        src/core/Repertoire.cpp
        src/core/San.cpp
        src/core/Square.cpp
        src/core/StudyImport.cpp
        src/core/Util.cpp
        src/core/Uuid.cpp

        src/engine/Engine.cpp
        src/engine/StockfishRules.cpp
)

target_include_directories(RepertoireStockfishTests PRIVATE src tests)
target_compile_options(RepertoireStockfishTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(RepertoireStockfishTests PRIVATE SharpBlunderLog)

add_test(NAME RepertoireStockfishTests COMMAND RepertoireStockfishTests)
set_tests_properties(RepertoireStockfishTests PROPERTIES SKIP_RETURN_CODE 77)

add_executable(EngineTests
        tests/EngineTests.cpp

        src/engine/Engine.cpp
        src/engine/EngineCheck.cpp
)

target_include_directories(EngineTests PRIVATE src tests)
target_compile_options(EngineTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(EngineTests PRIVATE Threads::Threads SharpBlunderLog)

add_test(NAME EngineTests COMMAND EngineTests)

add_executable(BoardThemeTests
        tests/BoardThemeTests.cpp

        src/core/BoardTheme.cpp
)

target_include_directories(BoardThemeTests PRIVATE src tests)
target_compile_options(BoardThemeTests PRIVATE -Wall -Wextra -Wpedantic)

add_test(NAME BoardThemeTests COMMAND BoardThemeTests)

add_executable(DataFilesTests
        tests/DataFilesTests.cpp

        src/core/DataFiles.cpp
        src/core/Uuid.cpp
)

target_include_directories(DataFilesTests PRIVATE src tests)
target_compile_options(DataFilesTests PRIVATE -Wall -Wextra -Wpedantic)

add_test(NAME DataFilesTests COMMAND DataFilesTests)

add_executable(FileBrowserTests
        tests/FileBrowserTests.cpp

        src/core/FileBrowser.cpp
)

target_include_directories(FileBrowserTests PRIVATE src tests)
target_compile_options(FileBrowserTests PRIVATE -Wall -Wextra -Wpedantic)

add_test(NAME FileBrowserTests COMMAND FileBrowserTests)

add_executable(AssertTests
        tests/AssertTests.cpp
)

target_include_directories(AssertTests PRIVATE src tests)
target_compile_options(AssertTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(AssertTests PRIVATE SharpBlunderLog)

add_test(NAME AssertTests COMMAND AssertTests)

add_executable(LogTests
        tests/LogTests.cpp
)

target_include_directories(LogTests PRIVATE src tests)
target_compile_options(LogTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(LogTests PRIVATE SharpBlunderLog)

add_test(NAME LogTests COMMAND LogTests)

add_executable(PeriodTests
        tests/PeriodTests.cpp

        src/core/Period.cpp
)

target_include_directories(PeriodTests PRIVATE src tests)
target_compile_options(PeriodTests PRIVATE -Wall -Wextra -Wpedantic)

add_test(NAME PeriodTests COMMAND PeriodTests)

add_executable(I18nTests
        tests/I18nTests.cpp

        src/core/I18n.cpp
)

target_include_directories(I18nTests PRIVATE src tests)
target_compile_options(I18nTests PRIVATE -Wall -Wextra -Wpedantic)

add_test(NAME I18nTests COMMAND I18nTests)

add_executable(ChessComParserTests
        tests/ChessComParserTests.cpp

        src/core/ChessComParser.cpp
        src/core/GameImport.cpp
        src/core/GameSummary.cpp
        src/core/I18n.cpp
        src/core/TimeControl.cpp
)

target_include_directories(ChessComParserTests PRIVATE src tests)
target_compile_definitions(ChessComParserTests PRIVATE
        SHARPBLUNDER_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data"
)
target_compile_options(ChessComParserTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(ChessComParserTests PRIVATE nlohmann_json::nlohmann_json)

add_test(NAME ChessComParserTests COMMAND ChessComParserTests)

add_executable(GameListTests
        tests/GameListTests.cpp

        src/core/GameList.cpp
        src/core/GameSummary.cpp
        src/core/I18n.cpp
        src/core/TimeControl.cpp
)

target_include_directories(GameListTests PRIVATE src tests)
target_compile_options(GameListTests PRIVATE -Wall -Wextra -Wpedantic)

add_test(NAME GameListTests COMMAND GameListTests)

add_executable(ChessComClientTests
        tests/ChessComClientTests.cpp

        src/core/ChessComParser.cpp
        src/core/GameImport.cpp
        src/core/GameList.cpp
        src/core/GameSummary.cpp
        src/core/I18n.cpp
        src/core/TimeControl.cpp

        src/net/ChessComClient.cpp
)

target_include_directories(ChessComClientTests PRIVATE src tests)
target_compile_definitions(ChessComClientTests PRIVATE
        SHARPBLUNDER_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data"
)
target_compile_options(ChessComClientTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(ChessComClientTests PRIVATE nlohmann_json::nlohmann_json SharpBlunderLog)

add_test(NAME ChessComClientTests COMMAND ChessComClientTests)

add_executable(CurlHttpClientTests
        tests/CurlHttpClientTests.cpp

        src/net/CurlHttpClient.cpp
)

target_include_directories(CurlHttpClientTests PRIVATE src tests)
target_compile_options(CurlHttpClientTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(CurlHttpClientTests PRIVATE CURL::libcurl)

add_test(NAME CurlHttpClientTests COMMAND CurlHttpClientTests)

add_executable(GamesSyncerTests
        tests/GamesSyncerTests.cpp

        src/core/ChessComParser.cpp
        src/core/GameImport.cpp
        src/core/GameList.cpp
        src/core/GameSummary.cpp
        src/core/I18n.cpp
        src/core/TimeControl.cpp

        src/net/ChessComClient.cpp
        src/net/GamesSyncer.cpp
)

target_include_directories(GamesSyncerTests PRIVATE src tests)
target_compile_options(GamesSyncerTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(GamesSyncerTests PRIVATE nlohmann_json::nlohmann_json Threads::Threads SharpBlunderLog)

add_test(NAME GamesSyncerTests COMMAND GamesSyncerTests)

add_executable(AssessmentTests
        tests/AssessmentTests.cpp

        src/core/Assessment.cpp
        src/core/BoardTheme.cpp
        src/core/I18n.cpp
        src/core/Score.cpp
)

target_include_directories(AssessmentTests PRIVATE src tests)
target_compile_options(AssessmentTests PRIVATE -Wall -Wextra -Wpedantic)

add_test(NAME AssessmentTests COMMAND AssessmentTests)

add_executable(GameAnalysisTests
        tests/GameAnalysisTests.cpp

        src/core/GameAnalysis.cpp
        src/core/Move.cpp
        src/core/Position.cpp
        src/core/Square.cpp
        src/core/Util.cpp
)

target_include_directories(GameAnalysisTests PRIVATE src tests)
target_compile_options(GameAnalysisTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(GameAnalysisTests PRIVATE nlohmann_json::nlohmann_json SharpBlunderLog)

add_test(NAME GameAnalysisTests COMMAND GameAnalysisTests)

add_executable(AnalysisJobTests
        tests/AnalysisJobTests.cpp

        src/core/AnalysisJob.cpp
        src/core/Assessment.cpp
        src/core/BoardTheme.cpp
        src/core/DrawRules.cpp
        src/core/GameAnalysis.cpp
        src/core/GameState.cpp
        src/core/I18n.cpp
        src/core/Material.cpp
        src/core/Move.cpp
        src/core/Position.cpp
        src/core/San.cpp
        src/core/Score.cpp
        src/core/Square.cpp
        src/core/Util.cpp
)

target_include_directories(AnalysisJobTests PRIVATE src tests)
target_compile_options(AnalysisJobTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(AnalysisJobTests PRIVATE nlohmann_json::nlohmann_json SharpBlunderLog)

add_test(NAME AnalysisJobTests COMMAND AnalysisJobTests)

add_executable(AnalysisWorkerTests
        tests/AnalysisWorkerTests.cpp

        src/core/AnalysisJob.cpp
        src/core/Assessment.cpp
        src/core/BoardTheme.cpp
        src/core/DrawRules.cpp
        src/core/GameAnalysis.cpp
        src/core/GameState.cpp
        src/core/I18n.cpp
        src/core/Material.cpp
        src/core/Move.cpp
        src/core/Position.cpp
        src/core/San.cpp
        src/core/Score.cpp
        src/core/Square.cpp
        src/core/Util.cpp

        src/engine/AnalysisWorker.cpp
)

target_include_directories(AnalysisWorkerTests PRIVATE src tests)
target_compile_options(AnalysisWorkerTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(AnalysisWorkerTests PRIVATE nlohmann_json::nlohmann_json Threads::Threads SharpBlunderLog)

add_test(NAME AnalysisWorkerTests COMMAND AnalysisWorkerTests)

# This test needs Stockfish (set STOCKFISH or have it in the PATH). Without it, the test ends with the code 77, and
# CTest shows it as skipped. All other tests work without an engine.
add_executable(StockfishEvaluatorTests
        tests/StockfishEvaluatorTests.cpp

        src/core/AnalysisJob.cpp
        src/core/Assessment.cpp
        src/core/BoardTheme.cpp
        src/core/DrawRules.cpp
        src/core/GameAnalysis.cpp
        src/core/GameState.cpp
        src/core/I18n.cpp
        src/core/Material.cpp
        src/core/Move.cpp
        src/core/Position.cpp
        src/core/San.cpp
        src/core/Score.cpp
        src/core/Square.cpp
        src/core/Util.cpp

        src/engine/AnalysisWorker.cpp
        src/engine/Engine.cpp
        src/engine/StockfishEvaluator.cpp
        src/engine/UciInfo.cpp
)

target_include_directories(StockfishEvaluatorTests PRIVATE src tests)
target_compile_options(StockfishEvaluatorTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(StockfishEvaluatorTests PRIVATE nlohmann_json::nlohmann_json Threads::Threads SharpBlunderLog)

add_test(NAME StockfishEvaluatorTests COMMAND StockfishEvaluatorTests)
set_tests_properties(StockfishEvaluatorTests PROPERTIES SKIP_RETURN_CODE 77)

add_executable(TutorTextTests
        tests/TutorTextTests.cpp

        src/core/Assessment.cpp
        src/core/BoardTheme.cpp
        src/core/GameAnalysis.cpp
        src/core/I18n.cpp
        src/core/Move.cpp
        src/core/Position.cpp
        src/core/Score.cpp
        src/core/Square.cpp
        src/core/TutorText.cpp
        src/core/Util.cpp
)

target_include_directories(TutorTextTests PRIVATE src tests)
target_compile_options(TutorTextTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(TutorTextTests PRIVATE nlohmann_json::nlohmann_json SharpBlunderLog)

add_test(NAME TutorTextTests COMMAND TutorTextTests)
