#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace ui::core
{
    std::wstring DecodeBytesAuto(std::string_view bytes);
    std::string EncodeToAnsi(std::wstring_view text);
    std::string EncodeToUtf8(std::wstring_view text);
    std::wstring Utf8ToWide(std::string_view text);

    std::wstring Trim(std::wstring_view s);
    std::wstring ToLower(std::wstring_view s);
    std::vector<std::wstring> SplitLines(std::wstring_view text);
    std::vector<std::wstring> ParseCsvLine(std::wstring_view line);

    std::wstring NowTimestampString();
    std::wstring TodayDateCompact();

    std::wstring ReadTextFileAuto(std::filesystem::path const& path);
    bool WriteTextFileAnsi(std::filesystem::path const& path, std::wstring const& content);
    bool AppendTextFileUtf8(std::filesystem::path const& path, std::wstring const& content);
}
