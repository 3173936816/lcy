add_library(lcy_test_common INTERFACE)
target_link_libraries(lcy_test_common INTERFACE lcy)

####### lcy

add_executable(object_pool_test object_pool.cc)
target_link_libraries(object_pool_test PRIVATE lcy_test_common)

####### system

add_executable(error_test system/error.cc)
target_link_libraries(error_test PRIVATE lcy_test_common)

####### asio

add_executable(timer_set_queue_test asio/timer_set_queue.cc)
target_link_libraries(timer_set_queue_test PRIVATE lcy_test_common)

add_executable(signal_set_queue_test asio/signal_set_queue.cc)
target_link_libraries(signal_set_queue_test PRIVATE lcy_test_common)

add_executable(signal_set_test asio/signal_set.cc)
target_link_libraries(signal_set_test PRIVATE lcy_test_common)

add_executable(signal_set_service_test asio/signal_set_service.cc)
target_link_libraries(signal_set_service_test PRIVATE lcy_test_common)

add_executable(steady_timer_test asio/steady_timer.cc)
target_link_libraries(steady_timer_test PRIVATE lcy_test_common)

add_executable(stream_socket_service_test asio/stream_socket_service.cc)
target_link_libraries(stream_socket_service_test PRIVATE lcy_test_common)

add_executable(scheduler_test asio/scheduler.cc)
target_link_libraries(scheduler_test PRIVATE lcy_test_common)

add_executable(basic_timer_service_test asio/basic_timer_service.cc)
target_link_libraries(basic_timer_service_test PRIVATE lcy_test_common)

add_executable(udp_socket_test asio/udp_socket.cc)
target_link_libraries(udp_socket_test PRIVATE lcy_test_common)

add_executable(tcp_socket_test asio/tcp_socket.cc)
target_link_libraries(tcp_socket_test PRIVATE lcy_test_common)

add_executable(basic_resolver_test asio/basic_resolver.cc)
target_link_libraries(basic_resolver_test PRIVATE lcy_test_common)

add_executable(strand_test asio/strand.cc)
target_link_libraries(strand_test PRIVATE lcy_test_common)

add_executable(work_guard_test asio/work_guard.cc)
target_link_libraries(work_guard_test PRIVATE lcy_test_common)

add_executable(stream_transferred_test asio/stream_transferred.cc)
target_link_libraries(stream_transferred_test PRIVATE lcy_test_common)

add_executable(func_type_test asio/func_type.cc)
target_link_libraries(func_type_test PRIVATE lcy_test_common)

####### bytra

add_executable(flat_buffer_test bytra/flat_buffer.cc)
target_link_libraries(flat_buffer_test PRIVATE lcy_test_common)

add_executable(ostream_test bytra/ostream.cc)
target_link_libraries(ostream_test PRIVATE lcy_test_common)

add_executable(header_fields_test bytra/http/header_fields.cc)
target_link_libraries(header_fields_test PRIVATE lcy_test_common)

add_executable(http_request_test bytra/http/request.cc)
target_link_libraries(http_request_test PRIVATE lcy_test_common)

add_executable(http_response_test bytra/http/response.cc)
target_link_libraries(http_response_test PRIVATE lcy_test_common)

add_executable(http_parser_test bytra/http/parser.cc)
target_link_libraries(http_parser_test PRIVATE lcy_test_common)

add_executable(http_stream_transferred_test bytra/http/stream_transferred.cc)
target_link_libraries(http_stream_transferred_test PRIVATE lcy_test_common)

####### websocket

add_executable(websocket_parser_test bytra/websocket/parser.cc)
target_link_libraries(websocket_parser_test PRIVATE lcy_test_common)

add_executable(websocket_handshake_test bytra/websocket/handshake.cc)
target_link_libraries(websocket_handshake_test PRIVATE lcy_test_common)

add_executable(websocket_stream_test bytra/websocket/stream_transferred.cc)
target_link_libraries(websocket_stream_test PRIVATE lcy_test_common)

####### server

add_executable(http_server_test server/http_server.cc)
target_link_libraries(http_server_test PRIVATE lcy_test_common)

add_executable(websocket_server_test server/websocket_server.cc)
target_link_libraries(websocket_server_test PRIVATE lcy_test_common)

####### epoll

add_executable(epoll_behavior_test epoll/epoll_behavior.cc)
target_link_libraries(epoll_behavior_test PRIVATE lcy_test_common)
