#include "source-record-status.h"
#include "source-record.h"

#include <obs-frontend-api.h>
#include <obs-module.h>
#include <util/platform.h>

#include <QAction>
#include <QHeaderView>
#include <QMainWindow>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QHBoxLayout>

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
	table_->setColumnCount(13);
	table_->setHorizontalHeaderLabels({
		obs_module_text("SourceRecordStatusControls"),
		obs_module_text("SourceRecordStatusSource"),
		obs_module_text("SourceRecordStatusFilter"),
		obs_module_text("SourceRecordStatusEnabled"),
		obs_module_text("SourceRecordStatusRecording"),
		obs_module_text("SourceRecordStatusStreaming"),
		obs_module_text("SourceRecordStatusReplay"),
		obs_module_text("SourceRecordStatusResolution"),
		obs_module_text("SourceRecordStatusEncoderCodecView"),
		obs_module_text("SourceRecordStatusAudio"),
		obs_module_text("SourceRecordStatusContainer"),
		obs_module_text("SourceRecordStatusFrames"),
		obs_module_text("SourceRecordStatusOutputFileStatus"),
	});
	table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
	table_->setSelectionBehavior(QAbstractItemView::SelectRows);
	table_->setSelectionMode(QAbstractItemView::NoSelection);
	table_->setWordWrap(true);
	table_->horizontalHeader()->setStretchLastSection(false);
	for (int column = 0; column < table_->columnCount(); ++column) {
		if (column == 12) {
			table_->horizontalHeader()->setSectionResizeMode(
				column, QHeaderView::Stretch);
			continue;
		}
		table_->horizontalHeader()->setSectionResizeMode(
			column, QHeaderView::ResizeToContents);
	}
	table_->verticalHeader()->setVisible(false);
	table_->setAlternatingRowColors(true);

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(8, 8, 8, 8);
	layout->addWidget(table_);

	timer_ = new QTimer(this);
	timer_->setInterval(2000);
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

		QString source = status.source_name ? QString::fromUtf8(status.source_name) : QString();
		QString filter = status.filter_name ? QString::fromUtf8(status.filter_name) : QString();
		QString resolution =
			status.scaled_resolution
				? QString::fromUtf8(status.scaled_resolution)
				: (status.width && status.height
					   ? QString("%1 x %2").arg(status.width).arg(status.height)
					   : QString::fromUtf8(obs_module_text("SourceRecordStatusUnavailable")));
		QString frames = QString::number(static_cast<qlonglong>(status.total_frames));
		if (status.dropped_frames)
			frames += QString(" (")
				 + QString(obs_module_text("SourceRecordStatusDropped"))
					   .arg(status.dropped_frames)
				 + ")";
		QString path = status.output_path ? QString::fromUtf8(status.output_path) : QString();
		QString encoder;
		if (status.encoder_name)
			encoder = QString::fromUtf8(status.encoder_name);
		if (status.encoder_codec) {
			if (!encoder.isEmpty())
				encoder += "\n";
			encoder += QString::fromUtf8(status.encoder_codec);
		}
		if (status.view_format) {
			if (status.encoder_codec)
				encoder += " / ";
			else if (!encoder.isEmpty())
				encoder += "\n";
			encoder += QString::fromUtf8(status.view_format);
		}
		if (encoder.isEmpty())
			encoder = QString::fromUtf8(
				obs_module_text("SourceRecordStatusUnavailable"));
		QString audio =
			status.audio_name
				? QString::fromUtf8(status.audio_name)
				: QString::fromUtf8(obs_module_text("SourceRecordStatusUnavailable"));
		int audioDetail = audio.indexOf(" / ");
		if (audioDetail > 0) {
			audio = audio.left(audioDetail) + "\n" + audio.mid(audioDetail + 3);
		}
		QString container =
			status.container_format ? QString::fromUtf8(status.container_format).toUpper()
						: QString::fromUtf8(obs_module_text("SourceRecordStatusUnavailable"));

		table_->setItem(static_cast<int>(i), 1, new QTableWidgetItem(source));
		table_->setItem(static_cast<int>(i), 2, new QTableWidgetItem(filter));
		table_->setItem(static_cast<int>(i), 3,
				new QTableWidgetItem(
					status.filter_enabled
						? obs_module_text("SourceRecordStatusYes")
						: obs_module_text("SourceRecordStatusNo")));
		auto *recordingItem = new QTableWidgetItem(
			status.file_output_active
				? obs_module_text("SourceRecordStatusRecordingActive")
			: status.file_output_starting
				? obs_module_text("SourceRecordStatusStarting")
			: status.file_output_stopping
				? obs_module_text("SourceRecordStatusStopping")
			: status.record_requested
				? obs_module_text("SourceRecordStatusWaiting")
				: obs_module_text("SourceRecordStatusNo"));
		if (status.file_output_active)
			recordingItem->setForeground(QColor(46, 204, 113));
		table_->setItem(static_cast<int>(i), 4, recordingItem);
		auto *streamingItem = new QTableWidgetItem(
			status.stream_output_active
				? obs_module_text("SourceRecordStatusStreamingActive")
			: status.stream_output_starting
				? obs_module_text("SourceRecordStatusStarting")
			: status.stream_output_stopping
				? obs_module_text("SourceRecordStatusStopping")
			: status.stream_requested
				? obs_module_text("SourceRecordStatusWaiting")
				: obs_module_text("SourceRecordStatusNo"));
		if (status.stream_output_active)
			streamingItem->setForeground(QColor(46, 204, 113));
		table_->setItem(static_cast<int>(i), 5, streamingItem);
		auto *replayItem = new QTableWidgetItem(
			status.replay_output_active
				? obs_module_text("SourceRecordStatusActive")
			: status.replay_output_starting
				? obs_module_text("SourceRecordStatusStarting")
			: status.replay_output_stopping
				? obs_module_text("SourceRecordStatusStopping")
			: status.replay_requested
				? obs_module_text("SourceRecordStatusWaiting")
				: obs_module_text("SourceRecordStatusNo"));
		if (status.replay_output_active)
			replayItem->setForeground(QColor(46, 204, 113));
		table_->setItem(static_cast<int>(i), 6, replayItem);
		table_->setItem(static_cast<int>(i), 7, new QTableWidgetItem(resolution));
		table_->setItem(static_cast<int>(i), 8, new QTableWidgetItem(encoder));
		table_->setItem(static_cast<int>(i), 9, new QTableWidgetItem(audio));
		table_->setItem(static_cast<int>(i), 10, new QTableWidgetItem(container));
		table_->setItem(static_cast<int>(i), 11, new QTableWidgetItem(frames));
		QString outputFile;
		if (status.last_error && *status.last_error) {
			outputFile = QString::fromUtf8(
					     obs_module_text("SourceRecordStatusError"))
				     + ": ";
			outputFile += QString::fromUtf8(status.last_error);
		} else if (!path.isEmpty()) {
			outputFile = path;
		} else if (status.record_requested && status.start_failures > 0) {
			outputFile = QString::fromUtf8(
					     obs_module_text("SourceRecordStatusRetrying"))
				     .arg(status.start_failures);
		} else if (status.record_requested) {
			outputFile = QString::fromUtf8(
				obs_module_text("SourceRecordStatusWaiting"));
		} else {
			outputFile = QString::fromUtf8(
				obs_module_text("SourceRecordStatusIdle"));
		}
		auto *outputFileItem = new QTableWidgetItem(outputFile);
		outputFileItem->setTextAlignment(
			Qt::Alignment(Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap));
		outputFileItem->setToolTip(outputFile);
		if (status.last_error && *status.last_error)
			outputFileItem->setForeground(QColor(231, 76, 60));
		table_->setItem(static_cast<int>(i), 12, outputFileItem);

		auto *controls = new QWidget(table_);
		auto *controlsLayout = new QHBoxLayout(controls);
		controlsLayout->setContentsMargins(2, 2, 2, 2);
		controlsLayout->setSpacing(2);

		auto *toggle = new QPushButton(
			status.filter_enabled
				? obs_module_text("SourceRecordStatusDisable")
				: obs_module_text("SourceRecordStatusEnable"),
			controls);
		auto *split = new QPushButton(obs_module_text("SourceRecordStatusSplit"), controls);
		toggle->setStyleSheet("QPushButton { padding: 4px 8px; }");
		split->setStyleSheet("QPushButton { padding: 4px 8px; }");

		split->setEnabled(status.file_output_active);

		connect(toggle, &QPushButton::clicked, [i, status]() {
			if (status.filter_enabled)
				source_record_status_stop(i);
			else
				source_record_status_start(i);
		});
		connect(split, &QPushButton::clicked, [i]() {
			source_record_status_split(i);
		});

		controlsLayout->addWidget(toggle);
		controlsLayout->addWidget(split);
		table_->setCellWidget(static_cast<int>(i), 0, controls);

		source_record_status_free(&status);
	}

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
