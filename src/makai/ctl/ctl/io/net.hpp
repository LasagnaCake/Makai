#ifndef CTL_IO_NET_H
#define CTL_IO_NET_H

#include "../container/nullable.hpp"
#include "../container/strings/strings.hpp"
#include "../container/pointer/atomiccell.hpp"
#include "../os/socket.hpp"

CTL_NAMESPACE_BEGIN;

namespace IO::Net {
	template <Type::OneOf<OS::CNet::Connection, OS::CNet::Server, OS::CNet::Client> TSocket>
	struct Socket {
		struct Wrapper: TSocket {
			using TSocket::close;
			~Wrapper() {
				if constexpr (Type::OneOf<TSocket, OS::CNet::Server, OS::CNet::Client>)
					close();
			}
		};

		using Listener = Socket<OS::CNet::Connection>;

		Socket() {}

		Socket(Socket const&)	= default;
		Socket(Socket&&)		= default;

		Socket& operator=(Socket const&)	= default;
		Socket& operator=(Socket&&)			= default;

		bool open(String const& ip, u16 const port = 11037, OS::CNet::Socket::Type const type = decltype(type)::ST_TCP)
	 	requires (Type::OneOf<TSocket, OS::CNet::Server, OS::CNet::Client>) {
			OS::CNet::Socket::Config cfg;
			if (ip.find(':')) {
				auto parts = ip.split(':');
				if (parts.size() < 8) {
					auto const loc = parts.find("");
					parts.eraseLike("");
					parts.insert(loc-1, "0000", 8 - parts.size());
				}
				for (usize i = 0; i < 8; ++i)
					cfg.addr.words[i] = toUInt16(parts[i], 16);
				cfg.ipv6 = true;
			} else {
				auto parts = ip.split('.');
				for (usize i = 0; i < 4; ++i)
					cfg.addr.ipv4.addr[i] = toUInt16(parts[i], 10);
				cfg.ipv6 = false;
			}
			cfg.port = port;
			cfg.type = type;
			sock = sock.create();
			if (!sock->open(cfg)) {
				sock = null;
				return false;
			}
		}

		void open() requires (Type::OneOf<TSocket, OS::CNet::Server, OS::CNet::Client>) {
			if (!isOpen()) return;
			sock->close();
		}

		template <class T>
		Nullable<List<T>> recieve(usize const count = 1) const
		requires (Type::NoneOf<TSocket, OS::CNet::Server>) {
			if (!isOpen()) return nullptr;
			List<T> out;
			out.resize(count, T{});
			if (auto const total = sock->tryRead(out.data(), out.size())) {
				out.resize(total.value());
				return out;
			}
			return nullptr;
		}

		template <class T>
		Nullable<List<T>> recieveUntil(T const& end, usize const count = 1) const
		requires (Type::NoneOf<TSocket, OS::CNet::Server>) {
			if (!isOpen()) return nullptr;
			List<T> out;
			out.resize(count, T{});
			if (auto const total = sock->tryReadUntil(end, out.data(), out.size())) {
				out.resize(total.value());
				return out;
			}
			return nullptr;
		}

		template <class T>
		Nullable<List<T>> recieveAll(usize const chunks = 255) const
		requires (Type::NoneOf<TSocket, OS::CNet::Server>) {
			if (!isOpen()) return nullptr;
			List<T> out;
			while (auto const buf = recieve<T>(255))
				if (!buf.value().size()) break;
				else out.appendBack(buf.value());
			return out;
		}

		template <class T>
		Nullable<List<T>> recieveAllUntil(T const& end, usize const chunks = 255) const
		requires (Type::NoneOf<TSocket, OS::CNet::Server>) {
			if (!isOpen()) return nullptr;
			List<T> out;
			while (auto const buf = recieveUntil<T>(end, 255))
				if (!buf.value().size()) break;
				else out.appendBack(buf.value());
			return out;
		}

		template <class T>
		bool send(List<T> const& data) const
		requires (Type::NoneOf<TSocket, OS::CNet::Server>) {
			if (!isOpen()) return false;
			return sock->tryWrite(data.data(), data.size());
		}

		template <class T>
		bool send(T const& data) const
		requires (Type::NoneOf<TSocket, OS::CNet::Server>) {
			if (!isOpen()) return false;
			return sock->tryWrite(&data, 1);
		}

		bool isOpen() const {return sock;}

		bool listen(u32 const max = 32) requires (Type::Equal<TSocket, OS::CNet::Server>) {
			if (!isOpen()) return false;
			return sock->listen(max);
		}

		Nullable<Listener> accept() requires (Type::Equal<TSocket, OS::CNet::Server>) {
			if (!isOpen()) return null;
			auto const lid = sock->accept();
			if (!lid) return null;
			Listener lx;
			lx.sock = lx.sock.create(lid.value().handle());
			return lx;
		}

		bool connect() requires (Type::Equal<TSocket, OS::CNet::Client>) {
			if (!isOpen()) return false;
			return sock->connect();
		}

	protected:
		AtomicCell<Wrapper> socket() const {return sock;}

	private:
		AtomicCell<Wrapper> sock;

		inline static OS::CNet::Impl::API napi{};
	};

	struct Server: Socket<OS::CNet::Server> {};

	struct Client: Socket<OS::CNet::Client> {};
}

CTL_NAMESPACE_END

#endif
