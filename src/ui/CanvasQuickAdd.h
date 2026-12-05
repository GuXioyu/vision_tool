#pragma once

#include <QColor>
#include <QEvent>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QScreen>
#include <QGuiApplication>
#include <QVBoxLayout>
#include <QWidget>

#include <functional>

namespace StudioChrome
{

struct QuickNodeEntry {
    QString type;
    QString title;
    QString category;
    QString aliases;
    QColor accent = QColor(QStringLiteral("#007AFF"));
    int matchedPort = 0; // 拖线自动建节点时要连接的端口序号
};

/// Apple Spotlight 风格的快速添加节点浮层（支持 Tab/双击/拖线空白处兼容筛选）
class QuickAddPopup final : public QFrame
{
public:
    explicit QuickAddPopup(QWidget *parent = nullptr)
        : QFrame(parent, Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint)
    {
        setAttribute(Qt::WA_TranslucentBackground, true);
        setFixedSize(332, 376);

        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(8, 8, 8, 12);

        auto *card = new QFrame(this);
        card->setObjectName(QStringLiteral("quickAddCard"));
        card->setStyleSheet(QStringLiteral(
            "QFrame#quickAddCard {"
            "  background: rgba(255, 255, 255, 246);"
            "  border: 1px solid rgba(15, 23, 42, 28);"
            "  border-radius: 14px;"
            "}"
            "QListWidget {"
            "  background: transparent; border: 0; outline: 0; font-size: 9.5pt;"
            "}"
            "QListWidget::item {"
            "  padding: 6px 10px; border-radius: 8px; color: #1D1D1F;"
            "}"
            "QListWidget::item:selected {"
            "  background: rgba(0, 122, 255, 28); color: #0066D6; font-weight: 600;"
            "}"
            "QListWidget::item:hover:!selected {"
            "  background: rgba(15, 23, 42, 12);"
            "}"));

        auto *shadow = new QGraphicsDropShadowEffect(card);
        shadow->setBlurRadius(24);
        shadow->setOffset(0, 8);
        shadow->setColor(QColor(15, 23, 42, 34));
        card->setGraphicsEffect(shadow);

        auto *layout = new QVBoxLayout(card);
        layout->setContentsMargins(10, 10, 10, 10);
        layout->setSpacing(8);

        headerLabel_ = new QLabel(QStringLiteral("快速添加节点"), card);
        headerLabel_->setStyleSheet(
            QStringLiteral("color: #6E7482; font-size: 8.5pt; font-weight: 600; padding-left: 2px;"));

        searchEdit_ = new QLineEdit(card);
        searchEdit_->setPlaceholderText(QStringLiteral("输入节点名、中文或 cv2 函数…"));
        searchEdit_->setClearButtonEnabled(true);
        searchEdit_->installEventFilter(this);

        listWidget_ = new QListWidget(card);
        listWidget_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        listWidget_->installEventFilter(this);

        emptyLabel_ = new QLabel(QStringLiteral("没有匹配的节点"), card);
        emptyLabel_->setAlignment(Qt::AlignCenter);
        emptyLabel_->setStyleSheet(QStringLiteral("color: #868B98; font-size: 9pt; padding: 20px;"));
        emptyLabel_->hide();

        layout->addWidget(headerLabel_);
        layout->addWidget(searchEdit_);
        layout->addWidget(listWidget_, 1);
        layout->addWidget(emptyLabel_);
        outer->addWidget(card);

        connect(searchEdit_, &QLineEdit::textChanged, this, [this](const QString &text) {
            rebuildList(text);
        });
        connect(listWidget_, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
            acceptItem(item);
        });
        connect(listWidget_, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
            acceptItem(item);
        });
    }

    void openAt(const QPoint &globalPos,
                const QString &headerText,
                const QList<QuickNodeEntry> &entries,
                std::function<void(const QuickNodeEntry &)> onChosen)
    {
        entries_ = entries;
        onChosen_ = std::move(onChosen);
        headerLabel_->setText(headerText);
        searchEdit_->clear();
        rebuildList(QString());

        QPoint pos = globalPos + QPoint(8, 8);
        if (QScreen *scr = QGuiApplication::screenAt(globalPos)) {
            const QRect avail = scr->availableGeometry();
            const int maxX = qMax(avail.left() + 8, avail.right() - width() - 8);
            const int maxY = qMax(avail.top() + 8, avail.bottom() - height() - 8);
            pos.setX(qBound(avail.left() + 8, pos.x(), maxX));
            pos.setY(qBound(avail.top() + 8, pos.y(), maxY));
        }
        move(pos);
        show();
        raise();
        searchEdit_->setFocus();
    }

protected:
    bool eventFilter(QObject *obj, QEvent *event) override
    {
        if (event->type() == QEvent::KeyPress && (obj == searchEdit_ || obj == listWidget_)) {
            auto *ke = static_cast<QKeyEvent *>(event);
            if (ke->key() == Qt::Key_Escape) {
                close();
                return true;
            }
            if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
                acceptItem(listWidget_->currentItem());
                return true;
            }
            if (ke->key() == Qt::Key_Down && obj == searchEdit_) {
                const int next = qMin(listWidget_->count() - 1, listWidget_->currentRow() + 1);
                if (next >= 0) listWidget_->setCurrentRow(next);
                return true;
            }
            if (ke->key() == Qt::Key_Up && obj == searchEdit_) {
                const int prev = qMax(0, listWidget_->currentRow() - 1);
                if (listWidget_->count() > 0) listWidget_->setCurrentRow(prev);
                return true;
            }
        }
        return QFrame::eventFilter(obj, event);
    }

private:
    void rebuildList(const QString &rawQuery)
    {
        QString q = rawQuery.trimmed();
        if (q.startsWith(QStringLiteral("cv2."), Qt::CaseInsensitive)) q.remove(0, 4);

        listWidget_->clear();
        filtered_.clear();
        for (const auto &entry : entries_) {
            const bool match = q.isEmpty()
                               || entry.title.contains(q, Qt::CaseInsensitive)
                               || entry.type.contains(q, Qt::CaseInsensitive)
                               || entry.aliases.contains(q, Qt::CaseInsensitive)
                               || entry.category.contains(q, Qt::CaseInsensitive);
            if (!match) continue;
            const int idx = static_cast<int>(filtered_.size());
            filtered_.append(entry);

            const QString catShort = entry.category.section(QLatin1Char('/'), -1);
            auto *item = new QListWidgetItem(
                QStringLiteral("%1   [%2]").arg(entry.title, catShort), listWidget_);
            item->setData(Qt::UserRole, idx);
            item->setToolTip(entry.aliases.isEmpty() ? entry.title : entry.aliases);
        }
        const bool empty = listWidget_->count() == 0;
        emptyLabel_->setVisible(empty);
        listWidget_->setVisible(!empty);
        if (!empty) {
            listWidget_->setCurrentRow(0);
        }
    }

    void acceptItem(QListWidgetItem *item)
    {
        if (!item) return;
        bool ok = false;
        const int idx = item->data(Qt::UserRole).toInt(&ok);
        if (!ok || idx < 0 || idx >= filtered_.size()) return;
        const QuickNodeEntry chosen = filtered_.at(idx);
        auto cb = onChosen_;
        close();
        if (cb) cb(chosen);
    }

    QLabel *headerLabel_;
    QLineEdit *searchEdit_;
    QListWidget *listWidget_;
    QLabel *emptyLabel_;
    QList<QuickNodeEntry> entries_;
    QList<QuickNodeEntry> filtered_;
    std::function<void(const QuickNodeEntry &)> onChosen_;
};

} // namespace StudioChrome
