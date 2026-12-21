#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace mcmat::webui
{
	namespace prisma
	{
		// At kPostLoad, before any mod creates a view.
		void Install();
	}

	namespace magelight
	{
		void Start();
	}

	namespace scan
	{
		void Run(const std::filesystem::path& a_dataDir);
		std::vector<std::string> TextsOfJson(std::string_view a_data);
		std::vector<std::string> TextsOfHtml(std::string_view a_data);
	}
}
