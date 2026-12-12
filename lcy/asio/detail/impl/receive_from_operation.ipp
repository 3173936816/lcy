namespace lcy
{
namespace asio
{
namespace detail
{

template <
	typename Endpoint,
	typename MutableBufferView
>
class socket_service_base::receive_from_operation
{
public:
	typedef Endpoint endpoint_type;
	typedef MutableBufferView mutable_buffer_view_type;

public:
	receive_from_operation(socket_service_base* self,
		socket_impl& impl, endpoint_type& endpoint,
		mutable_buffer_view_type view, read_func_type func) :
		self_(self),
		impl_(&impl),
		endpoint_(&endpoint),
		view_(view),
		func_(std::move(func)) {}

	void operator()(lcy::system::error_code ec, int) const
	{
		ssize_t transferred_bytes = 0;

		if ( !ec ) {
			transferred_bytes = socket_ops::recvfrom(
				impl_->sockfd_, *endpoint_, view_, ec);

			if ( transferred_bytes == -1 ) {
				transferred_bytes = 0;
			}
		}

		func_(ec, transferred_bytes);
	}

private:
	socket_service_base* self_;

	socket_impl* impl_;
	endpoint_type* endpoint_;
	mutable_buffer_view_type view_;
	read_func_type func_;
};

}	// namespace detail
}	// namespace asio
}	// namespace lcy
