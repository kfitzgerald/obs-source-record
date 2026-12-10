#pragma once

#include <QDialog>
#include <QMap>

class QTableWidget;
class QTimer;
class QPlainTextEdit;
class QPushButton;

namespace Ui {
class StatusDialog;
}

class StatusDialog : public QDialog {
	Q_OBJECT

public:
	explicit StatusDialog(QWidget *parent = nullptr);
	~StatusDialog() override;

	void ToggleShowHide();

private slots:
	void refresh();

private:
	void appendHistory(const QString &entry);
	QTableWidget *table_;
	QTimer *timer_;
	QMap<QString, QString> previousState_;
	QPlainTextEdit *history_;
	Ui::StatusDialog *ui;
};
