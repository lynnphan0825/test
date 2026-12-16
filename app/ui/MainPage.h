#pragma once

#include <QFrame>
#include <QLabel>
#include <QPushButton>

#include "FrameView.h"

class FrameThread;

enum class ResultState { Idle, Ready, Capturing, Processing, Pass, Fail };

class MainPage : public QFrame {
    Q_OBJECT

public:
    explicit MainPage(QWidget* parent = nullptr);
    ~MainPage() override;

    void setFrameThread(FrameThread* thread);
    void setResultState(ResultState state);
    void setOkCount(int count);
    void setNgCount(int count);
    void setPreviewImage(const QImage& image);
    void setProdMode(bool isProd);
    void setPreviewState(FrameView::State state);
    void setHint(const QString& text);
    void setPreviewError(const QString& text);
    void setOverlays(const QVector<FrameView::Overlay>& overlays);
    bool hasPreview() const { return view_->hasImage(); }
    int okCount() const { return okCount_; }
    int ngCount() const { return ngCount_; }
    void retranslate();

signals:
    void startRequested();
    void stopRequested();
    void triggerRequested();
    void captureRequested();

private:
    void updateResultBanner();
    QString resultStateKey(ResultState state) const;

    FrameView* view_ = nullptr;
    QFrame* resultBanner_ = nullptr;
    QLabel* resultStateLabel_ = nullptr;
    QLabel* okCountLabel_ = nullptr;
    QLabel* ngCountLabel_ = nullptr;
    QPushButton* startButton_ = nullptr;
    QPushButton* stopButton_ = nullptr;
    QPushButton* triggerButton_ = nullptr;
    QPushButton* captureButton_ = nullptr;

    ResultState currentState_ = ResultState::Idle;
    int okCount_ = 0;
    int ngCount_ = 0;
    FrameThread* thread_ = nullptr;
};
