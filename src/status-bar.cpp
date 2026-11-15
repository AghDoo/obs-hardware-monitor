#include "process-usage.h"
#include "status-bar.h"

#include <obs.h>

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMainWindow>
#include <QPointer>
#include <QStatusBar>
#include <QTimer>

namespace {
QString format_ram(const std::optional<std::uint64_t> &bytes)
{
	if (!bytes)
		return QStringLiteral("—");

	constexpr double bytes_per_mb = 1'000'000.0;
	return QLocale().toString(static_cast<double>(*bytes) / bytes_per_mb, 'f', 0) + QStringLiteral(" MB");
}

QString format_percent(const std::optional<double> &percent)
{
	if (!percent)
		return QStringLiteral("—");
	return QLocale().toString(*percent, 'f', 1) + QLatin1Char('%');
}

class UsageFields final : public QObject {
public:
	UsageFields(QStatusBar *status_bar, const QString &ram_text, const QString &gpu_text) : QObject(status_bar)
	{
		auto *fps_frame = status_bar->findChild<QFrame *>(QStringLiteral("fpsFrame"));
		auto *layout = fps_frame ? qobject_cast<QHBoxLayout *>(fps_frame->parentWidget()->layout()) : nullptr;
		const int fps_index = layout ? layout->indexOf(fps_frame) : -1;

		if (fps_index < 0) {
			fallback = new QWidget(status_bar);
			layout = new QHBoxLayout(fallback);
			layout->setContentsMargins(0, 0, 0, 0);
		}

		ram_frame = new QFrame(layout->parentWidget());
		gpu_frame = new QFrame(layout->parentWidget());
		auto *ram = add_label(ram_frame, ram_text);
		auto *gpu = add_label(gpu_frame, gpu_text);
		layout->insertWidget(fps_index + 1, ram_frame);
		if (fallback) {
			auto *separator = new QFrame(fallback);
			separator->setFrameShape(QFrame::VLine);
			layout->addWidget(separator);
			layout->addWidget(gpu_frame);
			status_bar->addPermanentWidget(fallback);
		} else {
			layout->insertWidget(fps_index + 2, gpu_frame);
		}

		auto *timer = new QTimer(this);
		connect(timer, &QTimer::timeout, this, [this, ram, gpu, ram_text, gpu_text] {
			const auto usage = sampler.latest();
			ram->setText(ram_text.arg(format_ram(usage.ram_bytes)));
			gpu->setText(gpu_text.arg(format_percent(usage.gpu_percent)));
		});
		timer->start(1000);
	}

	~UsageFields() override
	{
		delete ram_frame.data();
		delete gpu_frame.data();
		delete fallback.data();
	}

private:
	static QLabel *add_label(QFrame *frame, const QString &text)
	{
		auto *label = new QLabel(text.arg(QStringLiteral("—")), frame);
		label->setTextFormat(Qt::PlainText);
		label->setAlignment(Qt::AlignCenter);
		label->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Maximum);
		auto *layout = new QHBoxLayout(frame);
		layout->setContentsMargins(0, 0, 0, 0);
		layout->addWidget(label);
		return label;
	}

	QPointer<QFrame> ram_frame;
	QPointer<QFrame> gpu_frame;
	QPointer<QWidget> fallback;
	ProcessUsageSampler sampler;
};

QPointer<UsageFields> usage_fields;
} // namespace

void status_bar_attach(void *main_window, const char *ram_text, const char *gpu_text)
{
	if (usage_fields)
		return;

	auto *window = static_cast<QMainWindow *>(main_window);
	if (!window) {
		blog(LOG_WARNING, "[obs-hardware-monitor] 找不到 OBS 主視窗");
		return;
	}

	const auto status_bars = window->findChildren<QStatusBar *>(Qt::FindDirectChildrenOnly);
	if (status_bars.size() != 1) {
		blog(LOG_WARNING, "[obs-hardware-monitor] 無法確認既有的 OBS 狀態列");
		return;
	}

	usage_fields = new UsageFields(status_bars.front(), QString::fromUtf8(ram_text), QString::fromUtf8(gpu_text));

	blog(LOG_INFO, "[obs-hardware-monitor] 已掛載 OBS RAM 與 GPU 狀態列");
}

void status_bar_detach(void)
{
	if (!usage_fields)
		return;

	delete usage_fields.data();
	blog(LOG_INFO, "[obs-hardware-monitor] 已移除 OBS RAM 與 GPU 狀態列");
}
