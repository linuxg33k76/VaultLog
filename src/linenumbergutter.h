#pragma once

#include <QColor>
#include <QFont>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QQuickTextDocument>

class QAbstractTextDocumentLayout;
class QTextDocument;

// Paints a line-number gutter synchronized with a QQuickTextDocument, including
// accurate vertical positioning for soft-wrapped lines and active-line highlighting.
class LineNumberGutter : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QQuickTextDocument *document READ document WRITE setDocument NOTIFY documentChanged)
    Q_PROPERTY(QFont font READ font WRITE setFont NOTIFY appearanceChanged)
    Q_PROPERTY(qreal scrollY READ scrollY WRITE setScrollY NOTIFY scrollYChanged)
    Q_PROPERTY(qreal topPadding READ topPadding WRITE setTopPadding NOTIFY appearanceChanged)
    Q_PROPERTY(int cursorPosition READ cursorPosition WRITE setCursorPosition NOTIFY cursorPositionChanged)
    Q_PROPERTY(QColor textColor READ textColor WRITE setTextColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor activeColor READ activeColor WRITE setActiveColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor backgroundColor READ backgroundColor WRITE setBackgroundColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor dividerColor READ dividerColor WRITE setDividerColor NOTIFY appearanceChanged)
    Q_PROPERTY(int lineCount READ lineCount NOTIFY lineCountChanged)
    Q_PROPERTY(qreal suggestedWidth READ suggestedWidth NOTIFY lineCountChanged)

public:
    explicit LineNumberGutter(QQuickItem *parent = nullptr);

    QQuickTextDocument *document() const { return m_quickDoc; }
    void setDocument(QQuickTextDocument *doc);

    QFont font() const { return m_font; }
    void setFont(const QFont &font);

    qreal scrollY() const { return m_scrollY; }
    void setScrollY(qreal y);

    qreal topPadding() const { return m_topPadding; }
    void setTopPadding(qreal pad);

    int cursorPosition() const { return m_cursorPosition; }
    void setCursorPosition(int pos);

    QColor textColor() const { return m_textColor; }
    void setTextColor(const QColor &color);

    QColor activeColor() const { return m_activeColor; }
    void setActiveColor(const QColor &color);

    QColor backgroundColor() const { return m_backgroundColor; }
    void setBackgroundColor(const QColor &color);

    QColor dividerColor() const { return m_dividerColor; }
    void setDividerColor(const QColor &color);

    int lineCount() const { return m_lineCount; }
    qreal suggestedWidth() const;

    void paint(QPainter *painter) override;

signals:
    void documentChanged();
    void scrollYChanged();
    void cursorPositionChanged();
    void appearanceChanged();
    void lineCountChanged();

private:
    void refreshConnections();
    void syncLineCount();

    QPointer<QQuickTextDocument> m_quickDoc;
    QPointer<QTextDocument> m_textDoc;
    QPointer<QAbstractTextDocumentLayout> m_layout;
    QFont m_font;
    qreal m_scrollY = 0.0;
    qreal m_topPadding = 18.0;
    int m_cursorPosition = 0;
    QColor m_textColor = QColor("#8e8e96");
    QColor m_activeColor = QColor("#c49a52");
    QColor m_backgroundColor = Qt::transparent;
    QColor m_dividerColor = QColor("#3a3a40");
    int m_lineCount = 1;
};
