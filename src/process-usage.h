#pragma once

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <thread>

struct ProcessUsage {
	std::optional<std::uint64_t> ram_bytes;
	std::optional<double> gpu_percent;
};

class ProcessUsageSampler {
public:
	ProcessUsageSampler();
	~ProcessUsageSampler();

	ProcessUsage latest() const;

private:
	void sample();

	mutable std::mutex mutex;
	std::condition_variable wake;
	ProcessUsage latest_usage;
	bool stopping = false;
	std::thread worker;
};
