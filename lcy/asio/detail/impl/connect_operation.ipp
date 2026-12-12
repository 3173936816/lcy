namespace lcy
{
namespace asio
{
namespace detail
{

template <typename Endpoint>
class socket_service_base::connect_operation
{
public:
	typedef Endpoint endpoint_type;

public:
	connect_operation(socket_service_base* self,
		socket_impl& impl, connect_func_type func) :
		self_(self),
		impl_(&impl),
		func_(std::move(func)) {}

	void operator()(lcy::system::error_code ec, int) const
	{
		if ( !ec ) {
			int errorc = 0;
			socklen_t len = sizeof(errorc);

			if ( !socket_ops::getsockopt(impl_->sockfd_, 
					SOL_SOCKET, SO_ERROR, &errorc, &len, ec) ) {
				ec = lcy::system::error_code(errorc);
			}
		}

		func_(ec);
	}

private:
	socket_service_base* self_;
	socket_impl* impl_;
	connect_func_type func_;
};

}	// namespace detail
}	// namespace asio
}	// namespace lcy
