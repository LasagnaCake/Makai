#ifndef MAKAILIB_NET_H
#define MAKAILIB_NET_H

#include "../compat/ctl.hpp"

namespace Makai::Net {
	namespace Sock = IO::Net;
	using namespace Sock;
}

#include "file.hpp"
#include "http.hpp"
#include "uri.hpp"

namespace MkNet = Makai::Net;

#endif
