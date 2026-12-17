#ifndef CTL_OS_SOCKET_H
#define CTL_OS_SOCKET_H

#ifdef CTL_ON_WINDOWS
#include <winsock2.h>
#include <ws2ipdef.h>
#else
#include <sys/socket.h>
#include <netinet/in.h>
#endif

#include "../container/nullable.hpp"

CTL_NAMESPACE_BEGIN;

namespace OS::CNet {

namespace Impl {
	struct API {
		API() {
			#ifdef CTL_ON_WINDOWS
			if (initCount++) return;
			WSADATA dat;
			int err = WSAStartup(MAKEWORD(2, 0), &dat);
			if (err) return;
			#endif
		}

		~API() {
			#ifdef CTL_ON_WINDOWS
			if (!--initCount)
				WSACleanup();
			#endif
		}

		inline static usize initCount = 0;
		#ifdef CTL_NET_HANDLE_INIT
		inline static API napi{};
		#endif
	};
}

struct Connection {
	#ifdef CTL_ON_WINDOWS
	using Handle = SOCKET;
	#else
	using Handle = int;
	#endif

	constexpr static Handle NONE = -1;

	Connection(Handle const id = NONE): id(id) {}

	Connection(Connection&&)		= default;
	Connection(Connection const&)	= default;

	Connection& operator=(Connection&&)			= default;
	Connection& operator=(Connection const&)	= default;

	template <class T>
	constexpr Nullable<usize> tryRead(ref<T> const out, usize const count = 1) {
		if (id == NONE) return null;
		if (!out) return null;
		auto const total = read(id, out, count * sizeof(T));
		if (total == NONE) return null;
		return total / sizeof(T);
	}

	template <class T>
	constexpr Nullable<usize> tryReadUntil(T const& end, ref<T> out, usize count = 1) {
		if (!isOpen()) return null;
		if (!out) return null;
		usize total = 0;
		while (count) {
			auto const t = read(id, out++, sizeof(T));
			if (t < 0) return null;
			total += t;
			if (*(out-1) == end) break;
			--count;
		}
		return (total - sizeof(T)) / sizeof(T);
	}

	template <class T>
	constexpr bool tryWrite(ref<T const> const data, usize const count = 1) {
		if (!isOpen()) return false;
		if (!data) return false;
		return write(id, data, count * sizeof(T)) != -1;
	}

	bool isOpen() const {return id != NONE;}

	Handle handle() const {return id;}

	void close() {
		if (!isOpen()) return;
		#ifdef CTL_ON_WINDOWS
		closesocket(id);
		#else
		::close(id);
		#endif
		id = NONE;
	}

	friend constexpr void swap(Connection& a, Connection& b) {
		swap(a.id, b.id);
	}

private:
	friend struct Socket;

	Handle id;
};

struct Socket: private CNet::Connection {
	using Connection::isOpen, Connection::handle, Connection::close;

	using typename Connection::Handle;

	enum class Type: u16 {
		ST_TCP,
		ST_UDP
	};

	struct Config {
		union Address {
			As<u8[16]>	bytes;
			As<u16[8]>	words;
			struct IPV6 {
				As<u32[4]>	addr;
			} ipv6;
			struct IPV4 {
				As<u8[16]>	padding;
				As<u8[4]>	addr;
			} ipv4;
		};
		Address	addr;
		u16		port	= 11037;
		Type	type	= Type::ST_TCP;
		bool	ipv6	= false;
	};

	Socket() {}

	Socket(Socket&& other)				{swap(*this, other);				}
	Socket& operator=(Socket&& other)	{swap(*this, other); return *this;	}

	Socket(Socket const&)				= delete;
	Socket& operator=(Socket const&)	= delete;

	~Socket() {close();}

	bool open(Config const& cfg) {
		if (isOpen()) return true;
		int stype;
		switch (cfg.type) {
			case Type::ST_TCP: stype = SOCK_STREAM;	break;
			case Type::ST_UDP: stype = SOCK_DGRAM;	break;
		}
		id = socket(stype, cfg.ipv6 ? AF_INET6 : AF_INET, 0);
		if (id == Connection::NONE) return false;
		cf = cfg;
		return true;
	}

	Config const& config() const {return cf;}

	friend constexpr void swap(Socket& a, Socket& b) {
		swap(a.id, b.id);
		swap(a.cf, b.cf);
	}

private:
	Config cf;
};

struct Server: Socket {
	using typename CNet::Connection::Handle;

	struct Listener: private CNet::Connection {
		using CNet::Connection::Connection, CNet::Connection::isOpen, CNet::Connection::close;
	};

	bool listen(u16 const max = 32) {
		#ifdef CTL_ON_WINDOWS
		using sockaddr_in	= SOCKADDR_IN;
		using sockaddr_in6	= SOCKADDR_IN6;
		#endif
		if (!config().ipv6) {
			sockaddr_in addr;
			addr.sin_family = AF_INET;
			MX::memcpy((pointer)&addr.sin_addr, (pointer)config().addr.ipv4.addr, 4);
		    addr.sin_port = htons(config().port);
			if (::bind(handle(), (ref<sockaddr>)&addr, sizeof(addr)) < 0) return false;
		} else {
			sockaddr_in6 addr;
			addr.sin6_family = AF_INET6;
			MX::memcpy((pointer)&addr.sin6_addr, (pointer)config().addr.ipv6.addr, 16);
		    addr.sin6_port = htons(config().port);
			if (::bind(handle(), (ref<sockaddr>)&addr, sizeof(addr)) < 0) return false;
		}
		return ::listen(handle(), max) >= 0;
	}

	Nullable<Listener> accept() {
		sockaddr clientAddr;
		socklen_t clientLen;
		Handle client = ::accept(handle(), (ref<sockaddr>)&clientAddr, &clientLen);
		if (client == CNet::Connection::NONE) return null;
		return Listener(client);
	}
};

struct Client: Socket {
	bool connect() {
		#ifdef CTL_ON_WINDOWS
		using sockaddr_in	= SOCKADDR_IN;
		using sockaddr_in6	= SOCKADDR_IN6;
		#endif
		if (!config().ipv6) {
			sockaddr_in addr;
			addr.sin_family = AF_INET;
			MX::memcpy((pointer)&addr.sin_addr, (pointer)config().addr.ipv4.addr, 4);
		    addr.sin_port = htons(config().port);
			if (::connect(handle(), (ref<sockaddr>)&addr, sizeof(addr)) < 0) return false;
		} else {
			sockaddr_in6 addr;
			addr.sin6_family = AF_INET6;
			MX::memcpy((pointer)&addr.sin6_addr, (pointer)config().addr.ipv6.addr, 16);
		    addr.sin6_port = htons(config().port);
			if (::connect(handle(), (ref<sockaddr>)&addr, sizeof(addr)) < 0) return false;
		}
		return true;
	}
};

}

CTL_NAMESPACE_END

#endif
