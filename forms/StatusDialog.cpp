#include "StatusDialog.h"
#include "source-record.h"
#include "ui_StatusDialog.h"

#include <obs-frontend-api.h>
#include <obs-module.h>
#include <util/platform.h>

#include <QAction>
#include <QApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QFileInfo>
#include <QHeaderView>
#include <QMainWindow>
#include <QPlainTextEdit>
#include <QPainter>
#include <QPushButton>
#include <QStyle>
#include <QTableWidget>
#include <QToolButton>
#include <QTextCursor>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QHBoxLayout>

namespace {
StatusDialog *status_dialog = nullptr;
QAction *status_action = nullptr;

static QIcon getGroupFolderIcon()
{
	QPixmap pixmap(":/res/images/sources/group.svg");
	pixmap = pixmap.scaled(QSize(16, 16), Qt::KeepAspectRatio, Qt::SmoothTransformation);
	if (pixmap.isNull())
		return QIcon();

	QColor foreground = QApplication::palette().color(QPalette::WindowText);
	QPainter painter(&pixmap);
	painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
	painter.fillRect(pixmap.rect(), foreground);
	painter.end();
	return QIcon(pixmap);
}
}

StatusDialog::StatusDialog(QWidget *parent)
	: QDialog(parent),
	  ui(new Ui::StatusDialog)
{
	ui->setupUi(this);
	setWindowTitle(obs_module_text("SourceRecordStatus"));
	resize(1400, 420);

	table_ = ui->statusTable;
	history_ = ui->historyTextEdit;
	ui->historyTextEdit->setPlaceholderText(
		obs_module_text("SourceRecordStatusHistory"));
	ui->clearHistoryButton->setText(
		obs_module_text("SourceRecordStatusClearHistory"));
	connect(ui->clearHistoryButton, &QPushButton::clicked, this, [this]() {
		history_->clear();
	});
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

	timer_ = new QTimer(this);
	timer_->setInterval(2000);
	connect(timer_, &QTimer::timeout, this, &StatusDialog::refresh);
	timer_->start();

	refresh();
}

StatusDialog::~StatusDialog()
{
	timer_->stop();
	delete ui;
}

void StatusDialog::appendHistory(const QString &entry)
{
	if (!history_)
		return;
	history_->appendPlainText(
		QDateTime::currentDateTime().toString("HH:mm:ss") + "  " + entry);
	if (history_->blockCount() > 200)
		history_->clear();
	QTextCursor cursor = history_->textCursor();
	cursor.movePosition(QTextCursor::End);
	history_->setTextCursor(cursor);
	history_->ensureCursorVisible();
}

void StatusDialog::ToggleShowHide()
{
	setVisible(!isVisible());
	if (isVisible())
		refresh();
}

void StatusDialog::refresh()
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
		if (status.view_rebuild_pending) {
			outputFile = QString::fromUtf8(
				obs_module_text("SourceRecordStatusRebuilding"));
		} else if (status.encoder_mismatch) {
			outputFile = QString::fromUtf8(
				obs_module_text("SourceRecordStatusEncoderMismatch"));
		} else if (status.last_error && *status.last_error) {
			outputFile = QString::fromUtf8(
					     obs_module_text("SourceRecordStatusError"))
				     + ": ";
			outputFile += QString::fromUtf8(status.last_error);
		} else if (!path.isEmpty()) {
			outputFile = path;
		} else if (status.record_requested && status.start_failures > 0) {
			uint64_t now = os_gettime_ns();
			uint64_t seconds = 0;
			if (status.next_retry_ns > now)
				seconds = (status.next_retry_ns - now + 999'999'999ULL) / 1'000'000'000ULL;
			outputFile = QString::fromUtf8(
					     obs_module_text("SourceRecordStatusRetryingCountdown"))
				     .arg(status.start_failures)
				     .arg(seconds);
		} else if (status.record_requested) {
			outputFile = QString::fromUtf8(
				obs_module_text("SourceRecordStatusWaiting"));
		} else {
			outputFile = QString::fromUtf8(
				obs_module_text("SourceRecordStatusIdle"));
		}
		if (status.split_enabled) {
			QString progress;
			if (status.split_max_size_mb > 0) {
				double sizePercent =
					status.split_current_size_mb * 100.0 /
					status.split_max_size_mb;
				if (sizePercent > 100.0)
					sizePercent = 100.0;
				progress += QString::fromUtf8(
						    obs_module_text("SourceRecordStatusSizePercent"))
					    .arg(sizePercent, 0, 'f', 0);
			}
			if (status.split_max_time_sec > 0) {
				double timePercent =
					status.split_current_time_sec * 100.0 /
					status.split_max_time_sec;
				if (timePercent > 100.0)
					timePercent = 100.0;
				if (!progress.isEmpty())
					progress += " / ";
				progress += QString::fromUtf8(
						    obs_module_text("SourceRecordStatusTimePercent"))
					    .arg(timePercent, 0, 'f', 0);
			}
			if (!progress.isEmpty())
				outputFile += "\n" + progress;
		}
		auto *outputFileItem = new QTableWidgetItem(outputFile);
		outputFileItem->setTextAlignment(
			Qt::Alignment(Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap));
		outputFileItem->setToolTip(outputFile);
		if (status.last_error && *status.last_error)
			outputFileItem->setForeground(QColor(231, 76, 60));
		table_->setItem(static_cast<int>(i), 12, outputFileItem);

		QString historyKey = source + "|" + filter;
		QString errorText = status.last_error
					    ? QString::fromUtf8(status.last_error)
					    : QString();
		QString state =
			QString("%1|%2|%3|%4|%5|%6|%7|%8|%9|%10")
				.arg(status.filter_enabled ? 1 : 0)
				.arg(status.file_output_active ? 1 : 0)
				.arg(status.stream_output_active ? 1 : 0)
				.arg(status.replay_output_active ? 1 : 0)
				.arg(status.view_rebuild_pending ? 1 : 0)
				.arg(status.encoder_mismatch ? 1 : 0)
				.arg(status.start_failures)
				.arg(errorText)
				.arg(status.split_count)
				.arg(status.split_reason ? QString::fromUtf8(status.split_reason)
							 : QString());
		QString previous = previousState_.value(historyKey);
		if (!previous.isEmpty()) {
			QStringList old = previous.split('|');
			if (old.size() >= 10) {
				QString historyName = source + " \u2192 " + filter;
				if (old[0].toInt() != (status.filter_enabled ? 1 : 0))
					appendHistory(historyName + ": " +
						      QString(status.filter_enabled
								      ? obs_module_text("SourceRecordStatusEnabled")
								      : obs_module_text("SourceRecordStatusDisabled")));
				if (old[1].toInt() != (status.file_output_active ? 1 : 0))
					appendHistory(historyName + ": " +
						      QString(status.file_output_active
								      ? obs_module_text("SourceRecordStatusRecordingActive")
								      : obs_module_text("SourceRecordStatusStopped")));
				if (old[2].toInt() != (status.stream_output_active ? 1 : 0))
					appendHistory(historyName + ": " +
						      QString(status.stream_output_active
								      ? obs_module_text("SourceRecordStatusStreamingActive")
								      : obs_module_text("SourceRecordStatusStopped")));
				if (old[3].toInt() != (status.replay_output_active ? 1 : 0))
					appendHistory(historyName + ": " +
						      QString(status.replay_output_active
								      ? obs_module_text("SourceRecordStatusActive")
								      : obs_module_text("SourceRecordStatusStopped")));
				if (old[4].toInt() != (status.view_rebuild_pending ? 1 : 0) &&
				    status.view_rebuild_pending)
					appendHistory(historyName + ": " +
						      QString::fromUtf8(obs_module_text(
							      "SourceRecordStatusRebuilding")));
				if (old[5].toInt() != (status.encoder_mismatch ? 1 : 0) &&
				    status.encoder_mismatch)
					appendHistory(historyName + ": " +
						      QString::fromUtf8(obs_module_text(
							      "SourceRecordStatusEncoderMismatch")));
				if (old[7] != errorText && !errorText.isEmpty())
					appendHistory(historyName + ": " +
						      QString::fromUtf8(obs_module_text(
							      "SourceRecordStatusError")) +
						      ": " + errorText);
				const uint64_t previousSplitCount =
					static_cast<uint64_t>(old[8].toULongLong());
				if (status.split_count > previousSplitCount &&
				    status.split_count > 0) {
					QString reason =
						status.split_reason
							? QString::fromUtf8(status.split_reason)
							: QString();
					QString reasonText;
					if (reason == "size")
						reasonText = QString::fromUtf8(
							obs_module_text(
								"SourceRecordStatusSplitBySize"));
					else if (reason == "time")
						reasonText = QString::fromUtf8(
							obs_module_text(
								"SourceRecordStatusSplitByTime"));
					else if (reason == "manual")
						reasonText = QString::fromUtf8(
							obs_module_text(
								"SourceRecordStatusSplitRequested"));
					else if (reason == "automatic")
						reasonText = QString::fromUtf8(
							obs_module_text(
								"SourceRecordStatusSplitAutomatic"));
					else
						reasonText = QString::fromUtf8(
							obs_module_text(
								"SourceRecordStatusSplitRequested"));
					appendHistory(historyName + ": " + reasonText);
				}
			}
		}
		previousState_[historyKey] = state;

		auto *controls = new QWidget(table_);
		auto *controlsLayout = new QHBoxLayout(controls);
		controlsLayout->setContentsMargins(2, 2, 2, 2);
		controlsLayout->setSpacing(2);

		auto *toggle = new QToolButton(controls);
		auto *split = new QToolButton(controls);
		auto *folder = new QToolButton(controls);

		folder->setIcon(getGroupFolderIcon());
		folder->setIconSize(QSize(16, 16));
		folder->setText(QString());
		folder->setToolTip(obs_module_text("SourceRecordStatusOpenFolder"));


		toggle->setText(status.filter_enabled
				? obs_module_text("SourceRecordStatusDisable")
				: obs_module_text("SourceRecordStatusEnable"));
		toggle->setToolButtonStyle(Qt::ToolButtonTextOnly);
		toggle->setCheckable(true);
		toggle->setChecked(status.file_output_active ||
				  status.stream_output_active ||
				  status.replay_output_active);

		split->setText(obs_module_text("SourceRecordStatusSplit"));
		split->setToolButtonStyle(Qt::ToolButtonTextOnly);

		toggle->setMinimumWidth(80);
		split->setMinimumWidth(52);
		folder->setFixedSize(34, 34);

		toggle->setFixedHeight(34);
		split->setFixedHeight(34);

                controls->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
		controlsLayout->setAlignment(Qt::AlignVCenter);

		split->setEnabled(status.file_output_active);
		folder->setEnabled(!path.isEmpty());

		connect(toggle, &QPushButton::clicked, [i, status]() {
			if (status.filter_enabled)
				source_record_status_stop(i);
			else
				source_record_status_start(i);
		});
		connect(split, &QPushButton::clicked, [i]() {
			source_record_status_split(i);
		});
		connect(folder, &QPushButton::clicked, [path]() {
			if (!path.isEmpty())
				QDesktopServices::openUrl(
					QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
		});

		controlsLayout->addWidget(toggle);
		controlsLayout->addWidget(split);
		controlsLayout->addWidget(folder);
		table_->setCellWidget(static_cast<int>(i), 0, controls);

		source_record_status_free(&status);
	}

	table_->resizeRowsToContents();
}

extern "C" void source_record_status_ui_init(void)
{
	obs_frontend_push_ui_translation(obs_module_get_string);
	auto *main_window = static_cast<QMainWindow *>(obs_frontend_get_main_window());
	status_dialog = new StatusDialog(main_window);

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
