#ifndef _LCY_BYTRA_WEBSOCKET_HANDSHAKE_HPP_
#define _LCY_BYTRA_WEBSOCKET_HANDSHAKE_HPP_

#include <cstddef>
#include <random>
#include <string>
#include <vector>

#include "lcy/system/error.hpp"
#include "lcy/bytra/http/method.hpp"
#include "lcy/bytra/http/status.hpp"
#include "lcy/bytra/http/version.hpp"
#include "lcy/bytra/http/request.hpp"
#include "lcy/bytra/http/response.hpp"
#include "lcy/bytra/websocket/error.hpp"
#include "lcy/bytra/websocket/detail/error.hpp"
#include "lcy/bytra/websocket/detail/sha1.hpp"
#include "lcy/bytra/websocket/detail/base64.hpp"
#include "lcy/bytra/websocket/detail/token_list.hpp"

namespace lcy
{
namespace bytra
{
namespace websocket
{

inline bool is_valid_client_key(const std::string& key)
{
    std::string decoded;

    if ( !detail::base64_decode(key, decoded) ) {
        return false;
    }

    return decoded.size() == 16;
}

inline std::string generate_client_key()
{
    unsigned char bytes[16];
    std::random_device device;

    for ( int i = 0; i < 16; ++i ) {
        bytes[i] = static_cast<unsigned char>(device() & 0xFFu);
    }

    return detail::base64_encode(bytes, sizeof(bytes));
}

inline std::string make_accept_key(const std::string& client_key)
{
    static const char guid[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

    std::string source = client_key;
    source += guid;

    unsigned char digest[20];
    detail::sha1(source.data(), source.size(), digest);

    return detail::base64_encode(digest, sizeof(digest));
}

template <typename DynamicBuffer>
bool is_upgrade_request(const http::request<DynamicBuffer>& request,
    lcy::system::error_code& ec)
{
    ec = detail::make_websocket_error_code(error::invalid_handshake);

    if ( request.get_method() != http::method::get ) {
        return false;
    }

    if ( request.get_version() != http::version::http_1_1 ) {
        return false;
    }

    if ( request.body_container().size() != 0 ) {
        return false;
    }

    if ( detail::header_count(request, "Host") != 1 ) {
        return false;
    }

    auto host = request.get_field("Host");
    if ( host == request.field_end() || host->second.empty() ) {
        return false;
    }

    if ( !detail::tokens_contain(
            detail::header_tokens(request, "Upgrade"), "websocket") ) {
        return false;
    }

    if ( !detail::tokens_contain(
            detail::header_tokens(request, "Connection"), "Upgrade") ) {
        return false;
    }

    if ( detail::header_count(request, "Sec-WebSocket-Version") != 1 ) {
        return false;
    }

    auto version = request.get_field("Sec-WebSocket-Version");
    if ( version == request.field_end() || version->second != "13" ) {
        return false;
    }

    if ( detail::header_count(request, "Sec-WebSocket-Key") != 1 ) {
        return false;
    }

    auto key = request.get_field("Sec-WebSocket-Key");
    if ( key == request.field_end()
            || !is_valid_client_key(key->second) ) {
        return false;
    }

    ec = detail::make_websocket_error_code(error::success);
    return true;
}

template <typename DynamicBuffer>
void make_upgrade_request(http::request<DynamicBuffer>& request,
    const std::string& target, const std::string& host,
    const std::vector<std::string>& subprotocols,
    const std::string& key, lcy::system::error_code& ec)
{
    if ( !is_valid_client_key(key) ) {
        ec = detail::make_websocket_error_code(error::invalid_handshake);
        return;
    }

    request.set_method(http::method::get);
    request.set_target(target);
    request.set_version(http::version::http_1_1);
    request.remove_all_fields();
    request.body_container().clear();

    request.set_field("Host", host);
    request.set_field("Upgrade", "websocket");
    request.set_field("Connection", "Upgrade");
    request.set_field("Sec-WebSocket-Key", key);
    request.set_field("Sec-WebSocket-Version", "13");

    if ( !subprotocols.empty() ) {
        std::string value;
        for ( std::size_t i = 0; i < subprotocols.size(); ++i ) {
            if ( i > 0 ) {
                value += ", ";
            }
            value += subprotocols[i];
        }

        request.set_field("Sec-WebSocket-Protocol", value);
    }

    ec = detail::make_websocket_error_code(error::success);
}

template <typename DynamicBuffer>
void make_upgrade_request(http::request<DynamicBuffer>& request,
    const std::string& target, const std::string& host,
    const std::vector<std::string>& subprotocols,
    lcy::system::error_code& ec)
{
    make_upgrade_request(request, target, host, subprotocols,
        generate_client_key(), ec);
}

template <typename DynamicBuffer>
std::string make_upgrade_response(
    const http::request<DynamicBuffer>& request,
    http::response<DynamicBuffer>& response,
    const std::vector<std::string>& supported_subprotocols,
    lcy::system::error_code& ec)
{
    if ( !is_upgrade_request(request, ec) ) {
        return std::string();
    }

    auto key = request.get_field("Sec-WebSocket-Key");

    response.set_status(http::status::switching_protocols);
    response.set_version(http::version::http_1_1);
    response.remove_all_fields();
    response.body_container().clear();

    response.set_field("Upgrade", "websocket");
    response.set_field("Connection", "Upgrade");
    response.set_field("Sec-WebSocket-Accept",
        make_accept_key(key->second));

    std::string selected;

    std::vector<std::string> tokens =
        detail::header_tokens(request, "Sec-WebSocket-Protocol");

    for ( std::size_t i = 0; i < tokens.size() && selected.empty();
            ++i ) {
        for ( std::size_t j = 0;
                j < supported_subprotocols.size(); ++j ) {
            if ( tokens[i] == supported_subprotocols[j] ) {
                selected = tokens[i];
                break;
            }
        }
    }

    if ( !selected.empty() ) {
        response.set_field("Sec-WebSocket-Protocol", selected);
    }

    ec = detail::make_websocket_error_code(error::success);
    return selected;
}

template <typename DynamicBuffer>
std::string verify_upgrade_response(
    const http::request<DynamicBuffer>& request,
    const http::response<DynamicBuffer>& response,
    lcy::system::error_code& ec)
{
    if ( !is_upgrade_request(request, ec) ) {
        return std::string();
    }

    ec = detail::make_websocket_error_code(error::invalid_handshake);

    if ( response.get_status() != http::status::switching_protocols ) {
        return std::string();
    }

    if ( !detail::tokens_contain(
            detail::header_tokens(response, "Upgrade"), "websocket") ) {
        return std::string();
    }

    if ( !detail::tokens_contain(
            detail::header_tokens(response, "Connection"), "Upgrade") ) {
        return std::string();
    }

    auto request_key = request.get_field("Sec-WebSocket-Key");
    auto accept = response.get_field("Sec-WebSocket-Accept");
    if ( request_key == request.field_end()
            || accept == response.field_end()
            || accept->second != make_accept_key(request_key->second) ) {
        return std::string();
    }

    if ( detail::header_count(response, "Sec-WebSocket-Extensions") != 0 ) {
        return std::string();
    }

    std::vector<std::string> selected_tokens =
        detail::header_tokens(response, "Sec-WebSocket-Protocol");
    if ( selected_tokens.size() > 1 ) {
        return std::string();
    }

    std::string selected;
    if ( !selected_tokens.empty() ) {
        selected = selected_tokens[0];
    }

    if ( !selected.empty() ) {
        std::vector<std::string> offered =
            detail::header_tokens(request, "Sec-WebSocket-Protocol");

        bool found = false;
        for ( std::size_t i = 0; i < offered.size(); ++i ) {
            if ( offered[i] == selected ) {
                found = true;
                break;
            }
        }

        if ( !found ) {
            return std::string();
        }
    }

    ec = detail::make_websocket_error_code(error::success);
    return selected;
}

}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_HANDSHAKE_HPP_
