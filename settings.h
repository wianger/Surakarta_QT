#ifndef SETTINGS_H
#define SETTINGS_H

#include <QDialog>

namespace Ui {
class Settings;
}

/// Board size, seconds per move and the no-capture limit for a local game, starting from the
/// values given.
class Settings : public QDialog {
    Q_OBJECT

   public:
    Settings(unsigned int boardsize, unsigned int countdown, unsigned int round, QWidget* parent = nullptr);
    ~Settings() override;
    unsigned int boardsize, countdown, round;

   private slots:
    void on_Confirm_clicked();

   private:
    Ui::Settings* ui;
};

#endif  // SETTINGS_H
