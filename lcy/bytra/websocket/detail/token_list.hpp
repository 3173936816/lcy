#ifndef _LCY_BYTRA_WEBSOCKET_DETAIL_TOKEN_LIST_HPP_
#define _LCY_BYTRA_WEBSOCKET_DETAIL_TOKEN_LIST_HPP_

#include <cstddef>
#include <string>
#include <vector>

namespace lcy
{
namespace bytra
{
namespace websocket
{
namespace detail
{

inline char ascii_lower(char c)
{
    return ( c >= 'A' && c <= 'Z' )
        ? static_cast<char>(c - 'A' + 'a') : c;
}

inline bool ascii_iequals(const std::string& value, const char* literal)
{
    std::size_t i = 0;
    for ( ; i < value.size() && literal[i] != '\0'; ++i ) {
        if ( ascii_lower(value[i]) != ascii_lower(literal[i]) ) {
            return false;
        }
    }

    return i == value.size() && literal[i] == '\0';
}

inline std::vector<std::string> token_list(const std::string& value)
{
    std::vector<std::string> tokens;

    const char* p = value.data();
    const char* const end = p + value.size();

    while ( p < end ) {
        while ( p < end && ( *p == ' ' || *p == '\t' || *p == ',' ) ) {
            ++p;
        }

        const char* begin = p;
        while ( p < end && *p != ',' ) {
            ++p;
        }

        const char* token_end = p;
        while ( token_end > begin
                && ( token_end[-1] == ' ' || token_end[-1] == '\t' ) ) {
            --token_end;
        }

        if ( token_end > begin ) {
            tokens.push_back(std::string(begin, token_end));
        }
    }

    return tokens;
}

inline bool token_list_contains(const std::string& value,
    const char* token)
{
    std::vector<std::string> tokens = token_list(value);

    for ( std::size_t i = 0; i < tokens.size(); ++i ) {
        if ( ascii_iequals(tokens[i], token) ) {
            return true;
        }
    }

    return false;
}

inline bool tokens_contain(const std::vector<std::string>& tokens,
    const char* token)
{
    for ( std::size_t i = 0; i < tokens.size(); ++i ) {
        if ( ascii_iequals(tokens[i], token) ) {
            return true;
        }
    }

    return false;
}

template <typename Message>
std::size_t header_count(const Message& message, const char* name)
{
    std::size_t count = 0;

    for ( auto it = message.field_begin(); it != message.field_end(); ++it ) {
        if ( ascii_iequals(it->first, name) ) {
            ++count;
        }
    }

    return count;
}

template <typename Message>
std::vector<std::string> header_tokens(const Message& message,
    const char* name)
{
    std::vector<std::string> result;

    for ( auto it = message.field_begin(); it != message.field_end(); ++it ) {
        if ( !ascii_iequals(it->first, name) ) {
            continue;
        }

        std::vector<std::string> tokens = token_list(it->second);
        result.insert(result.end(), tokens.begin(), tokens.end());
    }

    return result;
}

}   // namespace detail
}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_DETAIL_TOKEN_LIST_HPP_
