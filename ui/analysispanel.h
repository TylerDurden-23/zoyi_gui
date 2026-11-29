#pragma once

#include <QColor>
#include <QVector>
#include <QWidget>

class QCheckBox;
class QLabel;
class QTabWidget;
class QTimer;

// One plot: x linear or log, y in dB (or degrees), one or two traces,
// a hover readout. Gaps (NaN y) break the line.
class AnalysisPlot : public QWidget {
    Q_OBJECT
public:
    explicit AnalysisPlot(QWidget *parent = nullptr);
    struct Trace {
        QVector<double> x, y;
        QColor color;
        QString unit;          // "dBV", "dB", "deg"
        bool rightAxis = false; // phase on the right scale
    };
    void setTraces(const QVector<Trace> &traces);
    void setLogX(bool on);
    void setMarker(double x, const QString &text); // NaN x: none
    void setEmptyText(const QString &text);

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *) override;

private:
    double toX(double v, const QRectF &r) const;
    double fromX(double px, const QRectF &r) const;
    QVector<Trace> m_traces;
    bool m_logX = false;
    double m_x0 = 0, m_x1 = 1;
    double m_markerX = qQNaN();
    QString m_markerText, m_empty;
    int m_hoverX = -1;
};

// FFT and Bode from the meter (OpenOSC SYST:CAP? DATA SPEC / BODE).
// FFT: WAV:SPEC? every 250 ms while shown; the meter must show its FFT
// view (Analyze > Display > FFT), otherwise the answer is empty.
// Bode: BODE:STAT? every 500 ms; BODE:DATA? when the sweep or its
// measured count changed. Tags 80-89 through MainWindow -> FramePump::request.
class AnalysisPanel : public QWidget {
    Q_OBJECT
public:
    explicit AnalysisPanel(QWidget *parent = nullptr);

    static constexpr int kTagFirst = 80;
    static constexpr int kTagLast = 89;

    void setAvailable(bool spec, bool bode); // from SYST:CAP?
    void setActive(bool on);                 // connected, scope mode, dock shown
    void onReply(int tag, const QString &text, const QByteArray &raw);

signals:
    void wantRequest(int tag, const QString &cmd, bool raw);

private:
    enum Tag { TSpec = 80, TBodeStat, TBodeData };
    void tick();
    void showSpectrum(const QByteArray &raw);
    void showBode(const QByteArray &raw);
    bool m_spec = false, m_bode = false, m_active = false;
    bool m_specBusy = false, m_statBusy = false, m_dataBusy = false;
    QString m_bodeKey;  // "sweep,measured" of the last BODE:DATA? asked
    QString m_bodeHave; // ... and of the one shown
    QTabWidget *m_tabs = nullptr;
    AnalysisPlot *m_fft = nullptr, *m_gain = nullptr;
    QLabel *m_fftInfo = nullptr, *m_bodeInfo = nullptr;
    QCheckBox *m_fftLog = nullptr;
    QTimer *m_timer = nullptr;
    int m_tick = 0;
};
