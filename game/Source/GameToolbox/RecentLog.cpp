#include "GameToolbox/RecentLog.h"

#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>

#include "axmol/base/Logging.h"

namespace
{
	std::mutex s_lock;
	std::deque<std::string> s_lines;

	// the user's home folder as the system names it (a path in a log line names the account otherwise)
	const std::vector<std::string>& homes()
	{
		static const std::vector<std::string> list = [] {
			std::vector<std::string> out;
			for (const char* var : {"HOME", "USERPROFILE"})
				if (const char* v = std::getenv(var); v && std::strlen(v) > 3)
				{
					std::string h = v;
					out.push_back(h);
					// (Windows paths are also written with forward slashes)
					for (char& c : h)
						if (c == '\\') c = '/';
					if (h != out.back()) out.push_back(h);
				}
			return out;
		}();
		return list;
	}

	std::string clean(std::string_view in)
	{
		std::string s(in);
		while (!s.empty() && (s.back() == '\n' || s.back() == '\r'))
			s.pop_back();
		for (const auto& h : homes())
			for (size_t at = s.find(h); at != std::string::npos; at = s.find(h, at + 1))
				s.replace(at, h.size(), "~");
		// account credentials and tokens: the value up to the next separator
		for (const char* key : {"gjp2=", "gjp=", "password=", "token=", "secret="})
			for (size_t at = s.find(key); at != std::string::npos; at = s.find(key, at + 1))
			{
				const size_t v = at + std::strlen(key);
				size_t end = v;
				while (end < s.size() && s[end] != '&' && s[end] != ' ' && s[end] != '"' && s[end] != '\'')
					++end;
				s.replace(v, end - v, "<hidden>");
			}
		if (s.size() > 500)
		{
			s.resize(500);
			s += "...";
		}
		return s;
	}

	class EngineLogOutput : public ax::ILogOutput
	{
	public:
		void write(ax::LogItem& item, const char* tag) override
		{
			GameToolbox::keepLogLine(item.message());
			ax::writeLog(item, tag);
		}
	};
}

void GameToolbox::keepLogLine(std::string_view line)
{
	std::string s = clean(line);
	if (s.empty())
		return;
	std::lock_guard<std::mutex> l(s_lock);
	s_lines.push_back(std::move(s));
	while (s_lines.size() > kRecentLogLines)
		s_lines.pop_front();
}

std::vector<std::string> GameToolbox::recentLog()
{
	std::lock_guard<std::mutex> l(s_lock);
	return {s_lines.begin(), s_lines.end()};
}

void GameToolbox::captureEngineLog()
{
	static EngineLogOutput output;
	ax::setLogOutput(&output);
}
