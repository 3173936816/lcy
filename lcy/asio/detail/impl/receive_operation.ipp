namespace lcy
{
namespace asio
{
namespace detail
{

template <typename MutableBufferView>
class socket_service_base::receive_operation
{
public:
	typedef MutableBufferView mutable_buffer_view_type;

public:
	receive_operation(socket_service_base* self,
		socket_impl& impl, mutable_buffer_view_type view,
		read_func_type func) :
		self_(self),
		impl_(&impl),
		view_(view),
		func_(std::move(func)) {}

	void operator()(lcy::system::error_code ec, int) const
	{
		ssize_t transferred_bytes = 0;

		if ( !ec ) {
			transferred_bytes = socket_ops::recv(impl_->sockfd_, view_, ec);

			if ( transferred_bytes == -1 ) {
				transferred_bytes = 0;
			}
		}

		func_(ec, transferred_bytes);
	}

private:
	socket_service_base* self_;
	socket_impl* impl_;
	mutable_buffer_view_type view_;
	read_func_type func_;
};

}	// namespace detail
}	// namespace asio
}	// namespace lcy
