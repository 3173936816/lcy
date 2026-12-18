add_library(lcy_test_common INTERFACE)
target_link_libraries(lcy_test_common INTERFACE lcy)

####### lcy

add_executable(noncopyable_test noncopyable.cc)
target_link_libraries(noncopyable_test PRIVATE lcy_test_common)

add_executable(object_pool_test object_pool.cc)
target_link_libraries(object_pool_test PRIVATE lcy_test_common)

add_executable(version_test version.cc)
target_link_libraries(version_test PRIVATE lcy_test_common)

####### system

add_executable(error_test system/error.cc)
target_link_libraries(error_test PRIVATE lcy_test_common)

####### asio

add_executable(asio_header_test asio/asio_header.cc)
target_link_libraries(asio_header_test PRIVATE lcy_test_common)

add_executable(io_context_test asio/io_context.cc)
target_link_libraries(io_context_test PRIVATE lcy_test_common)

add_executable(buffer_view_test asio/buffer_view.cc)
target_link_libraries(buffer_view_test PRIVATE lcy_test_common)

add_executable(socket_option_test asio/socket_option.cc)
target_link_libraries(socket_option_test PRIVATE lcy_test_common)

add_executable(basic_endpoint_test asio/basic_endpoint.cc)
target_link_libraries(basic_endpoint_test PRIVATE lcy_test_common)

add_executable(basic_unix_endpoint_test asio/basic_unix_endpoint.cc)
target_link_libraries(basic_unix_endpoint_test PRIVATE lcy_test_common)

add_executable(asio_error_test asio/error.cc)
target_link_libraries(asio_error_test PRIVATE lcy_test_common)

add_executable(throw_asio_exception_test asio/throw_asio_exception.cc)
target_link_libraries(throw_asio_exception_test PRIVATE lcy_test_common)

add_executable(operation_test asio/operation.cc)
target_link_libraries(operation_test PRIVATE lcy_test_common)

add_executable(conditionally_mutex_test asio/conditionally_mutex.cc)
target_link_libraries(conditionally_mutex_test PRIVATE lcy_test_common)

add_executable(conditionally_condition_variable_test asio/conditionally_condition_variable.cc)
target_link_libraries(conditionally_condition_variable_test PRIVATE lcy_test_common)

add_executable(service_repository_test asio/service_repository.cc)
target_link_libraries(service_repository_test PRIVATE lcy_test_common)

add_executable(socket_ops_test asio/socket_ops.cc)
target_link_libraries(socket_ops_test PRIVATE lcy_test_common)

add_executable(basic_socket_test asio/basic_socket.cc)
target_link_libraries(basic_socket_test PRIVATE lcy_test_common)

add_executable(basic_acceptor_test asio/basic_acceptor.cc)
target_link_libraries(basic_acceptor_test PRIVATE lcy_test_common)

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

add_executable(system_timer_test asio/system_timer.cc)
target_link_libraries(system_timer_test PRIVATE lcy_test_common)

add_executable(stream_socket_service_test asio/stream_socket_service.cc)
target_link_libraries(stream_socket_service_test PRIVATE lcy_test_common)

add_executable(datagram_socket_service_test asio/datagram_socket_service.cc)
target_link_libraries(datagram_socket_service_test PRIVATE lcy_test_common)

add_executable(scheduler_test asio/scheduler.cc)
target_link_libraries(scheduler_test PRIVATE lcy_test_common)

add_executable(reactor_test asio/reactor.cc)
target_link_libraries(reactor_test PRIVATE lcy_test_common)

add_executable(basic_timer_service_test asio/basic_timer_service.cc)
target_link_libraries(basic_timer_service_test PRIVATE lcy_test_common)

add_executable(udp_socket_test asio/udp_socket.cc)
target_link_libraries(udp_socket_test PRIVATE lcy_test_common)

add_executable(tcp_socket_test asio/tcp_socket.cc)
target_link_libraries(tcp_socket_test PRIVATE lcy_test_common)

add_executable(local_stream_test asio/local_stream.cc)
target_link_libraries(local_stream_test PRIVATE lcy_test_common)

add_executable(local_datagram_test asio/local_datagram.cc)
target_link_libraries(local_datagram_test PRIVATE lcy_test_common)

add_executable(basic_resolver_test asio/basic_resolver.cc)
target_link_libraries(basic_resolver_test PRIVATE lcy_test_common)

add_executable(strand_test asio/strand.cc)
target_link_libraries(strand_test PRIVATE lcy_test_common)

add_executable(strand_service_test asio/strand_service.cc)
target_link_libraries(strand_service_test PRIVATE lcy_test_common)

add_executable(work_guard_test asio/work_guard.cc)
target_link_libraries(work_guard_test PRIVATE lcy_test_common)

add_executable(stream_transferred_test asio/stream_transferred.cc)
target_link_libraries(stream_transferred_test PRIVATE lcy_test_common)

add_executable(stream_random_test asio/stream_random.cc)
target_link_libraries(stream_random_test PRIVATE lcy_test_common)

add_executable(func_type_test asio/func_type.cc)
target_link_libraries(func_type_test PRIVATE lcy_test_common)

####### bytra

add_executable(flat_buffer_test bytra/flat_buffer.cc)
target_link_libraries(flat_buffer_test PRIVATE lcy_test_common)

add_executable(ostream_test bytra/ostream.cc)
target_link_libraries(ostream_test PRIVATE lcy_test_common)

add_executable(header_fields_test bytra/http/header_fields.cc)
target_link_libraries(header_fields_test PRIVATE lcy_test_common)

add_executable(http_message_test bytra/http/message.cc)
target_link_libraries(http_message_test PRIVATE lcy_test_common)

add_executable(http_method_test bytra/http/method.cc)
target_link_libraries(http_method_test PRIVATE lcy_test_common)

add_executable(http_status_test bytra/http/status.cc)
target_link_libraries(http_status_test PRIVATE lcy_test_common)

add_executable(http_version_test bytra/http/version.cc)
target_link_libraries(http_version_test PRIVATE lcy_test_common)

add_executable(http_error_test bytra/http/error.cc)
target_link_libraries(http_error_test PRIVATE lcy_test_common)

add_executable(http_request_test bytra/http/request.cc)
target_link_libraries(http_request_test PRIVATE lcy_test_common)

add_executable(http_response_test bytra/http/response.cc)
target_link_libraries(http_response_test PRIVATE lcy_test_common)

add_executable(http_parser_test bytra/http/parser.cc)
target_link_libraries(http_parser_test PRIVATE lcy_test_common)

add_executable(http_parser_random_test bytra/http/parser_random.cc)
target_link_libraries(http_parser_random_test PRIVATE lcy_test_common)

add_executable(http_stream_transferred_test bytra/http/stream_transferred.cc)
target_link_libraries(http_stream_transferred_test PRIVATE lcy_test_common)

####### server

add_executable(http_server_test server/http_server.cc)
target_link_libraries(http_server_test PRIVATE lcy_test_common)

####### epoll

add_executable(epoll_behavior_test epoll/epoll_behavior.cc)
target_link_libraries(epoll_behavior_test PRIVATE lcy_test_common)
