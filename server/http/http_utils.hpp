#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>

namespace HTTPUtils {
    inline std::string lowercase(std::string_view value) {
        std::string result{value};

        for(auto& character : result) {
            character = static_cast<char>(
                std::tolower(static_cast<unsigned char>(character))
            );
        }

        return result;
    }

    // HTTP methods and field names share the same token character set.
    constexpr bool is_token_character(unsigned char c) noexcept {
        return (c >= 'A' && c <= 'Z')
            || (c >= 'a' && c <= 'z')
            || (c >= '0' && c <= '9')
            || std::string_view{"!#$%&'*+-.^_`|~"}.find(c) != std::string_view::npos;
    }

    // Trimming a string
    inline void ltrim(std::string& str) {
        str.erase(str.begin(), std::find_if(str.begin(), str.end(), [](unsigned char ch) {
            return ch != ' ' && ch != '\t'; // Find first nonspace character
        }));
    }

    inline void rtrim(std::string& str) {
        str.erase(std::find_if(str.rbegin(), str.rend(), [](unsigned char ch) {
            return ch != ' ' && ch != '\t'; // Find first nonspace character from the back
        }).base(), str.end());
    }

    inline void trim(std::string& str) {
        ltrim(str);
        rtrim(str);
    }
}
