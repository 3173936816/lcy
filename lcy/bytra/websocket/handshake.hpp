#ifndef _LCY_BYTRA_WEBSOCKET_HANDSHAKE_HPP_
#define _LCY_BYTRA_WEBSOCKET_HANDSHAKE_HPP_

#include <cstddef>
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
#include "lcy/bytra/websocket/detail/client_key.hpp"
#include "lcy/bytra/websocket/detail/token_list.hpp"

namespace lcy
{
namespace bytra
{
namespace websocket
{

inline void make_accept_key(const std::string& client_key,
    std::string& accept_key)
{
    static const char guid[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

    std::string source = client_key;
    source += guid;

    unsigned char digest[20];
    detail::sha1(source.data(), source.size(), digest);

    detail::base64_encode(digest, sizeof(digest), accept_key);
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

    std::vector<std::string> tokens;
    detail::header_tokens(request, "Upgrade", tokens);
    if ( !detail::tokens_contain(tokens, "websocket") ) {
        return false;
    }

    detail::header_tokens(request, "Connection", tokens);
    if ( !detail::tokens_contain(tokens, "Upgrade") ) {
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
            || !detail::is_valid_client_key(key->second) ) {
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
    if ( !detail::is_valid_client_key(key) ) {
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
    std::string key;
    detail::generate_client_key(key);
    make_upgrade_request(request, target, host, subprotocols, key, ec);
}

template <typename DynamicBuffer>
void make_upgrade_response(
    const http::request<DynamicBuffer>& request,
    http::response<DynamicBuffer>& response,
    const std::vector<std::string>& supported_subprotocols,
    std::string& selected_subprotocol,
    lcy::system::error_code& ec)
{
    selected_subprotocol.clear();

    if ( !is_upgrade_request(request, ec) ) {
        return;
    }

    auto key = request.get_field("Sec-WebSocket-Key");

    response.set_status(http::status::switching_protocols);
    response.set_version(http::version::http_1_1);
    response.remove_all_fields();
    response.body_container().clear();

    response.set_field("Upgrade", "websocket");
    response.set_field("Connection", "Upgrade");

    std::string accept_key;
    make_accept_key(key->second, accept_key);
    response.set_field("Sec-WebSocket-Accept", accept_key);

    std::vector<std::string> tokens;
    detail::header_tokens(request, "Sec-WebSocket-Protocol", tokens);

    for ( std::size_t i = 0;
            i < tokens.size() && selected_subprotocol.empty(); ++i ) {
        for ( std::size_t j = 0;
                j < supported_subprotocols.size(); ++j ) {
            if ( tokens[i] == supported_subprotocols[j] ) {
                selected_subprotocol = tokens[i];
                break;
            }
        }
    }

    if ( !selected_subprotocol.empty() ) {
        response.set_field("Sec-WebSocket-Protocol",
            selected_subprotocol);
    }

    ec = detail::make_websocket_error_code(error::success);
}

template <typename DynamicBuffer>
void verify_upgrade_response(
    const http::request<DynamicBuffer>& request,
    const http::response<DynamicBuffer>& response,
    std::string& selected_subprotocol,
    lcy::system::error_code& ec)
{
    selected_subprotocol.clear();

    if ( !is_upgrade_request(request, ec) ) {
        return;
    }

    ec = detail::make_websocket_error_code(error::invalid_handshake);

    if ( response.get_status() != http::status::switching_protocols ) {
        return;
    }

    std::vector<std::string> tokens;
    detail::header_tokens(response, "Upgrade", tokens);
    if ( !detail::tokens_contain(tokens, "websocket") ) {
        return;
    }

    detail::header_tokens(response, "Connection", tokens);
    if ( !detail::tokens_contain(tokens, "Upgrade") ) {
        return;
    }

    auto request_key = request.get_field("Sec-WebSocket-Key");
    auto accept = response.get_field("Sec-WebSocket-Accept");

    std::string accept_key;
    if ( request_key == request.field_end()
            || accept == response.field_end() ) {
        return;
    }

    make_accept_key(request_key->second, accept_key);
    if ( accept->second != accept_key ) {
        return;
    }

    if ( detail::header_count(response, "Sec-WebSocket-Extensions") != 0 ) {
        return;
    }

    std::vector<std::string> selected_tokens;
    detail::header_tokens(response, "Sec-WebSocket-Protocol",
        selected_tokens);
    if ( selected_tokens.size() > 1 ) {
        return;
    }

    if ( !selected_tokens.empty() ) {
        selected_subprotocol = selected_tokens[0];
    }

    if ( !selected_subprotocol.empty() ) {
        std::vector<std::string> offered;
        detail::header_tokens(request, "Sec-WebSocket-Protocol", offered);

        bool found = false;
        for ( std::size_t i = 0; i < offered.size(); ++i ) {
            if ( offered[i] == selected_subprotocol ) {
                found = true;
                break;
            }
        }

        if ( !found ) {
            return;
        }
    }

    ec = detail::make_websocket_error_code(error::success);
}

}   // namespace websocket
}   // namespace bytra
}   // namespace lcy

#endif  // _LCY_BYTRA_WEBSOCKET_HANDSHAKE_HPP_
