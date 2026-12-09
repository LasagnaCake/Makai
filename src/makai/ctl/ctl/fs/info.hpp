#ifndef CTL_FS_INFO_H
#define CTL_FS_INFO_H

#include "../namespace.hpp"
#include "../container/strings/string.hpp"
#include "../container/nullable.hpp"
#include "../algorithm/strconv.hpp"

#include <fcntl.h>
#include <sys/stat.h>

CTL_NAMESPACE_BEGIN;

/// @brief Filesystem-related facilities.
namespace FS {
	struct Info {
		using CStat = struct stat;

		enum class Kind {
			FIK_FILE,
			FIK_DIR,
		};

		String	name;
		String	path;
		Kind	kind;

		static Nullable<Info> from(String path) {
			path.replace('\\', '/');
			if (auto const ts = stat(path)) {
				auto const st = ts.value();
				Info info;
				info.path = path;
				info.name = path.splitAtLast('/');
				info.kind = kindof(st);
				return info;
			} else return null;
		}

		static Kind kindof(CStat const& st) {
			auto const st = ts.value();
			if (st.st_mode & S_IFDIR) return Kind::FIK_DIR;
			else return Kind::FIK_FILE;
		}

		static bool isdir(CStat const& st)) {
			return (kindof(st) == Kind::FIK_DIR);
		}

		static bool isfile(CStat const& st)) {
			return (kindof(st) == Kind::FIK_FILE);
		}

		static Nullable<CStat> stat(String path) {
			CStat st;
			if (::stat(path.cstr(), &st) != 0) return null;
			return st;
		}
	};
}

CTL_NAMESPACE_END

#endif
