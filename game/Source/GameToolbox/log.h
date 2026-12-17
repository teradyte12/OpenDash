#pragma once
#include <fmt/format.h>

#include "GameToolbox/RecentLog.h"

namespace GameToolbox
{
	// one formatted line on stdout, also kept for bug reports (RecentLog.h)
	template <typename... Args>
	void log(fmt::format_string<Args...> format, Args&&... args)
	{
		const std::string line = fmt::format(format, std::forward<Args>(args)...);
		fmt::println("{}", line);
		keepLogLine(line);
	}
}
