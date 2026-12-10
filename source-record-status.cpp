#include "source-record-status.h"
#include "source-record.h"

#include <obs-frontend-api.h>
#include <obs-module.h>
#include <util/platform.h>

#include <QAction>
#include <QHeaderView>
#include <QMainWindow>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace {
SourceRecordStatusDialog *status_dialog = nullptr;
QAction *status_action = nullptr;
}

SourceRecordStatusDialog::SourceRecordStatusDialog(QWidget *parent)
	: QDialog(parent)
{
	setWindowTitle(obs_module_text("SourceRecordStatus"));
	resize(1400, 420);

	table_ = new QTableWidget(this);
	table_->setColumnCount(14);
	table_->setHorizontalHeaderLabels({
		"Source",
		"Filter",
		"Enabled",
		"Recording",
		"Streaming",
		"Replay",
		"Health",
		"View",
		"Resolution",
		"Encoder / Codec",
		"Audio",
		"Container",
		"Frames",
		"Output Path",
	});
	table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
	table_->setSelectionBehavior(QAbstractItemView::SelectRows);
	table_->setSelectionMode(QAbstractItemView::SingleSelection);
	table_->horizontalHeader()->setStretchLastSection(false);
	for (int column = 0; column < table_->columnCount() - 1; ++column)
		table_->horizontalHeader()->setSectionResizeMode(
			column, QHeaderView::ResizeToContents);
	table_->horizontalHeader()->setSectionResizeMode(
		table_->columnCount() - 1, QHeaderView::Stretch);
	table_->verticalHeader()->setVisible(false);
	table_->setAlternatingRowColors(true);

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(8, 8, 8, 8);
	layout->addWidget(table_);

	timer_ = new QTimer(this);
	timer_->setInterval(1000);
	connect(timer_, &QTimer::timeout, this, &SourceRecordStatusDialog::refresh);
	timer_->start();

	refresh();
}

SourceRecordStatusDialog::~SourceRecordStatusDialog()
{
	timer_->stop();
}

void SourceRecordStatusDialog::ToggleShowHide()
{
	setVisible(!isVisible());
	if (isVisible())
		refresh();
}

void SourceRecordStatusDialog::refresh()
{
	const size_t count = source_record_status_count();
	table_->setRowCount(static_cast<int>(count));

	for (size_t i = 0; i < count; ++i) {
		source_record_status status {};
		if (!source_record_status_get(i, &status))
			continue;

		QString health;
		if (status.file_output_starting)
			health = "Starting";
		else if (status.file_output_stopping)
			health = "Stopping";
		else if (status.file_output_active)
			health = "Recording";
		else if (status.record_requested && status.start_failures > 0)
			health = QString("Retrying (%1)").arg(status.start_failures);
		else if (status.record_requested)
			health = "Waiting";
		else
			health = "Idle";

		if (!status.last_error)
			status.last_error = nullptr;
		if (status.last_error && *status.last_error)
			health += QString(" - %1").arg(QString::fromUtf8(status.last_error));

		QString source = status.source_name ? QString::fromUtf8(status.source_name) : QString();
		QString filter = status.filter_name ? QString::fromUtf8(status.filter_name) : QString();
		QString view = status.view_format ? QString::fromUtf8(status.view_format) : "Unknown";
		QString resolution =
			status.scaled_resolution
				? QString::fromUtf8(status.scaled_resolution)
				: (status.width && status.height
					   ? QString("%1 x %2").arg(status.width).arg(status.height)
					   : "Unavailable");
		QString frames = QString::number(static_cast<qlonglong>(status.total_frames));
		if (status.dropped_frames)
			frames += QString(" (%1 dropped)").arg(status.dropped_frames);
		QString path = status.output_path ? QString::fromUtf8(status.output_path) : QString();
		QString encoder;
		if (status.encoder_name)
			encoder = QString::fromUtf8(status.encoder_name);
		if (status.encoder_codec) {
			if (!encoder.isEmpty())
				encoder += " / ";
			encoder += QString::fromUtf8(status.encoder_codec);
		}
		if (encoder.isEmpty())
			encoder = "Unavailable";
		QString audio =
			status.audio_name ? QString::fromUtf8(status.audio_name) : "Unavailable";
		QString container =
			status.container_format ? QString::fromUtf8(status.container_format).toUpper()
						: "Unavailable";

		table_->setItem(static_cast<int>(i), 0, new QTableWidgetItem(source));
		table_->setItem(static_cast<int>(i), 1, new QTableWidgetItem(filter));
		table_->setItem(static_cast<int>(i), 2,
				new QTableWidgetItem(status.filter_enabled ? "Yes" : "No"));
		auto *recordingItem = new QTableWidgetItem(
			status.file_output_active
				? "Recording"
			: status.file_output_starting
				? "Starting"
			: status.file_output_stopping
				? "Stopping"
			: status.record_requested
				? "Waiting"
				: "No");
		if (status.file_output_active)
			recordingItem->setForeground(QColor(46, 204, 113));
		table_->setItem(static_cast<int>(i), 3, recordingItem);
		auto *streamingItem = new QTableWidgetItem(
			status.stream_output_active
				? "Streaming"
			: status.stream_output_starting
				? "Starting"
			: status.stream_output_stopping
				? "Stopping"
			: status.stream_requested
				? "Waiting"
				: "No");
		if (status.stream_output_active)
			streamingItem->setForeground(QColor(46, 204, 113));
		table_->setItem(static_cast<int>(i), 4, streamingItem);
		auto *replayItem = new QTableWidgetItem(
			status.replay_output_active
				? "Active"
			: status.replay_output_starting
				? "Starting"
			: status.replay_output_stopping
				? "Stopping"
			: status.replay_requested
				? "Waiting"
				: "No");
		if (status.replay_output_active)
			replayItem->setForeground(QColor(46, 204, 113));
		table_->setItem(static_cast<int>(i), 5, replayItem);
		table_->setItem(static_cast<int>(i), 6, new QTableWidgetItem(health));
		table_->setItem(static_cast<int>(i), 7, new QTableWidgetItem(view));
		table_->setItem(static_cast<int>(i), 8, new QTableWidgetItem(resolution));
		table_->setItem(static_cast<int>(i), 9, new QTableWidgetItem(encoder));
		table_->setItem(static_cast<int>(i), 10, new QTableWidgetItem(audio));
		table_->setItem(static_cast<int>(i), 11, new QTableWidgetItem(container));
		table_->setItem(static_cast<int>(i), 12, new QTableWidgetItem(frames));
		table_->setItem(static_cast<int>(i), 13, new QTableWidgetItem(path));

		source_record_status_free(&status);
	}

	table_->resizeColumnsToContents();
	table_->resizeRowsToContents();
}

extern "C" void source_record_status_ui_init(void)
{
	obs_frontend_push_ui_translation(obs_module_get_string);
	auto *main_window = static_cast<QMainWindow *>(obs_frontend_get_main_window());
	status_dialog = new SourceRecordStatusDialog(main_window);

	status_action =
		static_cast<QAction *>(
			obs_frontend_add_tools_menu_qaction(obs_module_text("SourceRecordStatus")));
	QObject::connect(status_action, &QAction::triggered, [] {
		if (status_dialog)
			status_dialog->ToggleShowHide();
	});
	obs_frontend_pop_ui_translation();
}

extern "C" void source_record_status_ui_unload(void)
{
	/* Qt owns both objects. The menu action belongs to OBS's main window and
	 * the dialog is parented to it, so module unload must not touch them
	 * after OBS has begun application shutdown. */
	status_action = nullptr;
	status_dialog = nullptr;
}
