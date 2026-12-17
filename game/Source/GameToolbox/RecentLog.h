#pragma once
#include <string>
#include <string_view>
#include <vector>

// OpenDash (not in GD): the last log lines, kept in memory for bug reports. Lines are cleaned before they are kept: the
// user's home folder becomes "~" and account credentials are blanked.
namespace GameToolbox
{
	constexpr size_t kRecentLogLines = 150;

	// keeps one line (thread-safe); the oldest goes past kRecentLogLines
	void keepLogLine(std::string_view line);
	// the kept lines, oldest first
	std::vector<std::string> recentLog();
	// engine log lines (AXLOG*) are kept too, and still printed as before
	void captureEngineLog();
}
