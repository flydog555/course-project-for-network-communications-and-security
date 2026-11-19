#include "pch.h"
#include "Core/EncodingUtils.h"

namespace ui::core
{
    namespace
    {
        std::wstring MultiByteToWide(UINT codePage, DWORD flags, char const* data, int size)
        {
            if (data == nullptr || size <= 0)
            {
                return {};
            }
            int required = ::MultiByteToWideChar(codePage, flags, data, size, nullptr, 0);
            if (required <= 0)
            {
                return {};
            }
            std::wstring result(static_cast<size_t>(required), L'\0');
            int converted = ::MultiByteToWideChar(codePage, flags, data, size, result.data(), required);
            if (converted <= 0)
            {
                return {};
            }
            return result;
        }
    }

    std::wstring DecodeBytesAuto(std::string_view bytes)
    {
        if (bytes.empty())
        {
            return {};
        }

        if (bytes.size() >= 3 &&
            static_cast<unsigned char>(bytes[0]) == 0xEF &&
            static_cast<unsigned char>(bytes[1]) == 0xBB &&
            static_cast<unsigned char>(bytes[2]) == 0xBF)
        {
            bytes.remove_prefix(3);
            if (bytes.empty())
            {
                return {};
            }
        }

        int const size = static_cast<int>(std::min<size_t>(bytes.size(), static_cast<size_t>(INT_MAX)));
        if (auto utf8 = MultiByteToWide(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), size); !utf8.empty())
        {
            return utf8;
        }

        UINT const oemCp = ::GetOEMCP();
        if (auto oem = MultiByteToWide(oemCp, 0, bytes.data(), size); !oem.empty())
        {
            return oem;
        }

        return MultiByteToWide(CP_ACP, 0, bytes.data(), size);
    }

    std::string EncodeToAnsi(std::wstring_view text)
    {
        if (text.empty())
        {
            return {};
        }
        int const size = static_cast<int>(std::min<size_t>(text.size(), static_cast<size_t>(INT_MAX)));
        int required = ::WideCharToMultiByte(CP_ACP, 0, text.data(), size, nullptr, 0, nullptr, nullptr);
        if (required <= 0)
        {
            return {};
        }
        std::string result(static_cast<size_t>(required), '\0');
        ::WideCharToMultiByte(CP_ACP, 0, text.data(), size, result.data(), required, nullptr, nullptr);
        return result;
    }

    std::string EncodeToUtf8(std::wstring_view text)
    {
        if (text.empty())
        {
            return {};
        }
        int const size = static_cast<int>(std::min<size_t>(text.size(), static_cast<size_t>(INT_MAX)));
        int required = ::WideCharToMultiByte(CP_UTF8, 0, text.data(), size, nullptr, 0, nullptr, nullptr);
        if (required <= 0)
        {
            return {};
        }
        std::string result(static_cast<size_t>(required), '\0');
        ::WideCharToMultiByte(CP_UTF8, 0, text.data(), size, result.data(), required, nullptr, nullptr);
        return result;
    }

    std::wstring Utf8ToWide(std::string_view text)
    {
        if (text.empty())
        {
            return {};
        }
        int const size = static_cast<int>(std::min<size_t>(text.size(), static_cast<size_t>(INT_MAX)));
        return MultiByteToWide(CP_UTF8, 0, text.data(), size);
    }

    std::wstring Trim(std::wstring_view s)
    {
        size_t start = 0;
        while (start < s.size() && (s[start] == L' ' || s[start] == L'\t' || s[start] == L'\r' || s[start] == L'\n'))
        {
            ++start;
        }
        size_t end = s.size();
        while (end > start && (s[end - 1] == L' ' || s[end - 1] == L'\t' || s[end - 1] == L'\r' || s[end - 1] == L'\n'))
        {
            --end;
        }
        return std::wstring(s.substr(start, end - start));
    }

    std::wstring ToLower(std::wstring_view s)
    {
        std::wstring result(s);
        for (wchar_t& ch : result)
        {
            ch = static_cast<wchar_t>(::towlower(ch));
        }
        return result;
    }

    std::vector<std::wstring> SplitLines(std::wstring_view text)
    {
        std::vector<std::wstring> lines;
        size_t start = 0;
        while (start <= text.size())
        {
            size_t pos = text.find(L'\n', start);
            if (pos == std::wstring_view::npos)
            {
                std::wstring_view tail = text.substr(start);
                if (!tail.empty() && tail.back() == L'\r')
                {
                    tail.remove_suffix(1);
                }
                if (!tail.empty())
                {
                    lines.emplace_back(tail);
                }
                break;
            }
            std::wstring_view line = text.substr(start, pos - start);
            if (!line.empty() && line.back() == L'\r')
            {
                line.remove_suffix(1);
            }
            lines.emplace_back(line);
            start = pos + 1;
            if (start == text.size())
            {
                break;
            }
        }
        return lines;
    }

    std::vector<std::wstring> ParseCsvLine(std::wstring_view line)
    {
        std::vector<std::wstring> fields;
        std::wstring current;
        bool inQuotes = false;

        for (size_t i = 0; i < line.size(); ++i)
        {
            wchar_t const ch = line[i];
            if (inQuotes)
            {
                if (ch == L'"')
                {
                    if (i + 1 < line.size() && line[i + 1] == L'"')
                    {
                        current.push_back(L'"');
                        ++i;
                    }
                    else
                    {
                        inQuotes = false;
                    }
                }
                else
                {
                    current.push_back(ch);
                }
            }
            else
            {
                if (ch == L'"')
                {
                    inQuotes = true;
                }
                else if (ch == L',')
                {
                    fields.push_back(Trim(current));
                    current.clear();
                }
                else
                {
                    current.push_back(ch);
                }
            }
        }
        fields.push_back(Trim(current));
        return fields;
    }

    std::wstring NowTimestampString()
    {
        SYSTEMTIME st{};
        ::GetLocalTime(&st);
        wchar_t buf[32]{};
        ::swprintf_s(buf, L"%04d-%02d-%02d %02d:%02d:%02d",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        return buf;
    }

    std::wstring TodayDateCompact()
    {
        SYSTEMTIME st{};
        ::GetLocalTime(&st);
        wchar_t buf[16]{};
        ::swprintf_s(buf, L"%04d%02d%02d", st.wYear, st.wMonth, st.wDay);
        return buf;
    }

    std::wstring ReadTextFileAuto(std::filesystem::path const& path)
    {
        std::ifstream ifs(path, std::ios::binary | std::ios::ate);
        if (!ifs)
        {
            return {};
        }
        auto const endPos = ifs.tellg();
        if (endPos <= 0)
        {
            return {};
        }
        std::string raw(static_cast<size_t>(endPos), '\0');
        ifs.seekg(0, std::ios::beg);
        ifs.read(raw.data(), static_cast<std::streamsize>(raw.size()));
        return DecodeBytesAuto(raw);
    }

    bool WriteTextFileAnsi(std::filesystem::path const& path, std::wstring const& content)
    {
        std::error_code ec;
        if (path.has_parent_path())
        {
            std::filesystem::create_directories(path.parent_path(), ec);
        }
        std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
        if (!ofs)
        {
            return false;
        }
        std::string encoded = EncodeToAnsi(content);
        ofs.write(encoded.data(), static_cast<std::streamsize>(encoded.size()));
        return ofs.good();
    }

    bool AppendTextFileUtf8(std::filesystem::path const& path, std::wstring const& content)
    {
        std::error_code ec;
        if (path.has_parent_path())
        {
            std::filesystem::create_directories(path.parent_path(), ec);
        }
        std::ofstream ofs(path, std::ios::binary | std::ios::app);
        if (!ofs)
        {
            return false;
        }
        std::string encoded = EncodeToUtf8(content);
        ofs.write(encoded.data(), static_cast<std::streamsize>(encoded.size()));
        return ofs.good();
    }
}
