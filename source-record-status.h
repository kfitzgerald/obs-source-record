#pragma once

#include <QDialog>

class QTableWidget;
class QTimer;

class SourceRecordStatusDialog : public QDialog {
	Q_OBJECT

public:
	explicit SourceRecordStatusDialog(QWidget *parent = nullptr);
	~SourceRecordStatusDialog() override;

	void ToggleShowHide();

private slots:
	void refresh();

private:
	QTableWidget *table_;
	QTimer *timer_;
};
