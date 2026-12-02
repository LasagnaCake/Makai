#ifndef MAKAILIB_NET_SERVER_H
#define MAKAILIB_NET_SERVER_H

#include "../compat/ctl.hpp"

namespace Makai::Net::Server {

	template <Type::OneOf<OS::Net::Server, OS::Net::Client> TSocket>
	struct Socket {
		bool open(String const& ip, u16 const port = 11037, OS::Net::Socket::Type const type = decltype(type)::ST_TCP) {
			OS::Net::Socket::Config cfg;
			if (ip.find(':')) {
				auto parts = ip.split(':');
				if (parts.size() < 8) {
					auto const loc = parts.find("");
					loc.eraseLike("");
					parts.insert(loc.value(), "0000", 8 - parts.size());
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

		template <class T>
		bool send(List<T> const& data) const {
			if (!isOpen()) return false;
			return sock->tryWrite(data.data(), data.size());
		}

		template <class T>
		Nullable<List<T>> recieve(usize const count = 1) const {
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
		Nullable<List<T>> recieveUntil(T const& end, usize const count = 1) const {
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
		Nullable<List<T>> recieveAll(usize const chunks = 255) const {
			if (!isOpen()) return nullptr;
			List<T> out;
			while (auto const buf = recieve<T>(255))
				if (!buf.value().size()) break;
				else out.appendBack(buf.value());
			return out;
		}

		template <class T>
		Nullable<List<T>> recieveAllUntil(T const& end, usize const chunks = 255) const {
			if (!isOpen()) return nullptr;
			List<T> out;
			while (auto const buf = recieveUntil<T>(end, 255))
				if (!buf.value().size()) break;
				else out.appendBack(buf.value());
			return out;
		}

		template <class T>
		bool send(List<T> const& data) const {
			return sock->tryWrite(data.data(), data.size());
		}

		template <class T>
		bool send(T const& data) const {
			return sock->tryWrite(&data, 1);
		}

		bool isOpen() const {return sock;}

	protected:
		AtomicCell<TSocket> socket() const {return sock;}

	private:
		AtomicCell<TSocket> sock;
	};

	struct Server: Socket<OS::Net::Server> {

	};

	struct Client: Socket<OS::Net::Client> {

	};
}

#endif
