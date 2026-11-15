#include "process-usage.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <psapi.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace {
std::optional<std::uint64_t> ram_bytes()
{
	PROCESS_MEMORY_COUNTERS process_memory{};
	process_memory.cb = sizeof(process_memory);
	if (!K32GetProcessMemoryInfo(GetCurrentProcess(), &process_memory, process_memory.cb))
		return std::nullopt;

	return process_memory.WorkingSetSize;
}

class GpuCounter {
public:
	~GpuCounter() { close(); }

	std::optional<double> read()
	{
		if (!counter && !open())
			return std::nullopt;

		if (PdhCollectQueryData(query) != ERROR_SUCCESS) {
			close();
			return std::nullopt;
		}
		if (!primed) {
			primed = true;
			return std::nullopt;
		}

		DWORD count = 0;
		auto *items = read_items(count);
		if (!items)
			return std::nullopt;

		bool provider_has_data = false;
		bool process_has_counter = false;
		std::optional<double> busiest;
		for (DWORD i = 0; i < count; ++i) {
			const auto &item = items[i];
			const bool is_obs = item.szName && std::wstring_view(item.szName).rfind(pid_prefix, 0) == 0;
			process_has_counter |= is_obs;
			const auto &value = item.FmtValue;
			if ((value.CStatus != PDH_CSTATUS_VALID_DATA && value.CStatus != PDH_CSTATUS_NEW_DATA) ||
			    !std::isfinite(value.doubleValue) || value.doubleValue < 0.0)
				continue;

			provider_has_data = true;
			if (is_obs)
				busiest = std::max(busiest.value_or(0.0), value.doubleValue);
		}

		if (!process_has_counter && provider_has_data)
			return 0.0;
		return busiest;
	}

private:
	bool open()
	{
		if (PdhOpenQueryW(nullptr, 0, &query) != ERROR_SUCCESS)
			return false;
		if (PdhAddEnglishCounterW(query, L"\\GPU Engine(*)\\Utilization Percentage", 0, &counter) ==
		    ERROR_SUCCESS)
			return true;
		close();
		return false;
	}

	void close()
	{
		if (query)
			PdhCloseQuery(query);
		query = nullptr;
		counter = nullptr;
		primed = false;
	}

	PDH_FMT_COUNTERVALUE_ITEM_W *read_items(DWORD &count)
	{
		for (int attempt = 0; attempt < 3; ++attempt) {
			auto bytes = static_cast<DWORD>(buffer.size() * sizeof(buffer.front()));
			auto *items = buffer.empty() ? nullptr
						     : reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W *>(buffer.data());
			const auto result =
				PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &bytes, &count, items);
			if (result == ERROR_SUCCESS)
				return items;
			if (result != PDH_MORE_DATA)
				break;
			if (items) {
				bytes = 0;
				if (PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &bytes, &count, nullptr) !=
				    PDH_MORE_DATA)
					break;
			}
			buffer.resize((bytes + sizeof(buffer.front()) - 1) / sizeof(buffer.front()));
		}
		return nullptr;
	}

	const std::wstring pid_prefix = L"pid_" + std::to_wstring(GetCurrentProcessId()) + L"_";
	PDH_HQUERY query = nullptr;
	PDH_HCOUNTER counter = nullptr;
	std::vector<std::max_align_t> buffer;
	bool primed = false;
};
} // namespace

ProcessUsageSampler::ProcessUsageSampler() : worker(&ProcessUsageSampler::sample, this) {}

ProcessUsageSampler::~ProcessUsageSampler()
{
	{
		std::lock_guard lock(mutex);
		stopping = true;
	}
	wake.notify_one();
	worker.join();
}

ProcessUsage ProcessUsageSampler::latest() const
{
	std::lock_guard lock(mutex);
	return latest_usage;
}

void ProcessUsageSampler::sample()
{
	using namespace std::chrono_literals;
	GpuCounter gpu;
	std::unique_lock lock(mutex);
	while (!stopping) {
		const auto next_sample = std::chrono::steady_clock::now() + 1s;
		lock.unlock();
		const ProcessUsage usage{ram_bytes(), gpu.read()};
		lock.lock();
		latest_usage = usage;
		wake.wait_until(lock, next_sample, [this] { return stopping; });
	}
}
