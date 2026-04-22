#include <iostream>
#include <chrono>
#include <optional>
#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <filesystem>
#include <stack>
#include <fstream>
#include <cstdint>
#include <cassert>

unsigned char ToLower(unsigned char input) {
	if (input >= 'A' && input <= 'Z') {
		return input - ('A' - 'a');
	}
	return input;
}

std::string LowerCase(std::string_view sv) {
	std::string lower = std::string(sv);
	std::transform(lower.begin(), lower.end(), lower.begin(), ToLower);
	return lower;
}

std::optional<int> GetParamNumber(int argc, char** argv, std::string_view param) {
	for (int i = 0; i < argc - 1; i++) {
		if (LowerCase(argv[i]) == LowerCase(param)) {
			return i;
		}
	}
	return { };
}

std::filesystem::path GetTimestampPath(int argc, char** argv) {
	std::optional<int> param_index = GetParamNumber(argc, argv, "--path");

	if (param_index.has_value()) {
		int path_index = *param_index + 1;
		assert(path_index < argc);
		return argv[path_index];
	}

	return "timestamp.bin";
}

enum class Mode {
	Save,
	Load
};

Mode GetMode(std::string_view sv) {
	if (LowerCase(sv) == "load")
		return Mode::Load;
	if (LowerCase(sv) == "save")
		return Mode::Save;

	throw std::invalid_argument("Invalid mode: " + std::string(sv));
}

std::string ModeToString(Mode mode) {
	if (mode == Mode::Save)
		return "Save";
	if (mode == Mode::Load)
		return "Load";

	throw std::invalid_argument("Invalid mode enum value");
}

using Clock = std::chrono::system_clock;
using TimePoint = Clock::time_point;
using Duration = Clock::duration;
TimePoint Now() { return Clock::now(); }

struct Unit {
	std::string_view name;
	int64_t value;
	int desired_digits;


	using UnitsArray = std::array<Unit, 4>;

	static UnitsArray GetUnits(Duration d) {
		using namespace std::chrono;

		hours h = duration_cast<hours>(d);
		d -= h;

		minutes m = duration_cast<minutes>(d);
		d -= m;

		seconds s = duration_cast<seconds>(d);
		d -= s;

		milliseconds ms = duration_cast<milliseconds>(d);

		return {
			Unit{ "h", h.count(), 2},
			Unit{ "m", m.count(), 2},
			Unit{ "s", s.count(), 2},
			Unit{ "ms", ms.count(), 3}
		};
	}
};

std::string FormatDuration(Duration d) {
	Unit::UnitsArray units = Unit::GetUnits(d);

	std::string ret;
	bool has_found_non_zero = false;

	for (const Unit& unit : units) {
		if (unit.value != 0)
			has_found_non_zero = true;

		if (has_found_non_zero) {
			ret += std::format("{:0{}}", unit.value, unit.desired_digits);
			ret += unit.name;
		}
	}

	if (!has_found_non_zero)
		return "0ms";

	return ret;
}

int64_t ToInt64(const TimePoint& tp) {
	return std::chrono::duration_cast<TimePoint::duration>(tp.time_since_epoch()).count();
}

TimePoint ToTimePoint(int64_t value) {
	return TimePoint(TimePoint::duration(value));
}

void SaveTime(const std::filesystem::path& path, const TimePoint& tp) {
	std::ofstream out(path, std::ios::binary);
	int64_t value = ToInt64(tp);
	out.write(reinterpret_cast<const char*>(&value), sizeof(value));
}

TimePoint LoadTime(const std::filesystem::path& path) {
	if (!std::filesystem::exists(path)) {
		throw std::runtime_error("Timestamp file does not exist: " + path.string());
	}
	std::ifstream in(path, std::ios::binary);
	int64_t value;
	in.read(reinterpret_cast<char*>(&value), sizeof(value));
	return ToTimePoint(value);
}

void LoadAndCompare(int argc, char** argv) {
	TimePoint loaded_time = LoadTime(GetTimestampPath(argc, argv));
	Duration duration = Now() - loaded_time;

	std::cout << "Time Difference: " << FormatDuration(duration) << std::endl;
}

int MainImpl(int argc, char** argv) {
	std::optional<int> param_index = GetParamNumber(argc, argv, "--mode");
	std::optional<int> verbose_index = GetParamNumber(argc, argv, "--verbose");

	if (param_index.has_value()) {
		int mode_index = *param_index + 1;
		assert(mode_index < argc);
		Mode mode = GetMode(argv[mode_index]);
		if (verbose_index.has_value()) {
			std::cout << "Selected mode: " << ModeToString(mode) << std::endl;
		}
		switch (mode) {
		case Mode::Save:
			SaveTime(GetTimestampPath(argc, argv), Now());
			break;
		case Mode::Load:
			LoadAndCompare(argc, argv);
			break;
		}
		return 0;
	}

	std::cerr << "No mode specified. Use --mode <mode>." << std::endl;
	return 1;
}

int main(int argc, char** argv) {
	try {
		MainImpl(argc, argv);
	} catch (const std::exception& ex) {
		std::cerr << "Error: " << ex.what() << std::endl;
		return 1;
	}
}
