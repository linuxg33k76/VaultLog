#include "linenumbergutter.h"

#include <QAbstractTextDocumentLayout>
#include <QFontMetricsF>
#include <QPainter>
#include <QTextBlock>
#include <QTextDocument>
#include <algorithm>
#include <cmath>

LineNumberGutter::LineNumberGutter(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setAntialiasing(false);
    setOpaquePainting(false);
    setClip(true);
    setRenderTarget(QQuickPaintedItem::Image);
    m_font.setPixelSize(11);
    connect(this, &QQuickItem::widthChanged, this, [this] { update(); });
    connect(this, &QQuickItem::heightChanged, this, [this] { update(); });
}

void LineNumberGutter::setDocument(QQuickTextDocument *doc) {
    if (m_quickDoc == doc)
        return;
    m_quickDoc = doc;
    refreshConnections();
    emit documentChanged();
    update();
}

void LineNumberGutter::setFont(const QFont &font) {
    if (m_font == font)
        return;
    m_font = font;
    emit appearanceChanged();
    emit lineCountChanged();
    update();
}

void LineNumberGutter::setScrollY(qreal y) {
    if (qFuzzyCompare(m_scrollY, y))
        return;
    m_scrollY = y;
    emit scrollYChanged();
    update();
}

void LineNumberGutter::setTopPadding(qreal pad) {
    if (qFuzzyCompare(m_topPadding, pad))
        return;
    m_topPadding = pad;
    emit appearanceChanged();
    update();
}

void LineNumberGutter::setCursorPosition(int pos) {
    if (m_cursorPosition == pos)
        return;
    m_cursorPosition = pos;
    emit cursorPositionChanged();
    update();
}

void LineNumberGutter::setTextColor(const QColor &color) {
    if (m_textColor == color)
        return;
    m_textColor = color;
    emit appearanceChanged();
    update();
}

void LineNumberGutter::setActiveColor(const QColor &color) {
    if (m_activeColor == color)
        return;
    m_activeColor = color;
    emit appearanceChanged();
    update();
}

void LineNumberGutter::setBackgroundColor(const QColor &color) {
    if (m_backgroundColor == color)
        return;
    m_backgroundColor = color;
    emit appearanceChanged();
    update();
}

void LineNumberGutter::setDividerColor(const QColor &color) {
    if (m_dividerColor == color)
        return;
    m_dividerColor = color;
    emit appearanceChanged();
    update();
}

qreal LineNumberGutter::suggestedWidth() const {
    const int digits = std::max(2, static_cast<int>(std::log10(std::max(1, m_lineCount))) + 1);
    const QFontMetricsF fm(m_font);
    return std::max<qreal>(36.0, std::ceil(fm.horizontalAdvance(QString(digits, '8')) + 18.0));
}

void LineNumberGutter::refreshConnections() {
    if (m_textDoc)
        disconnect(m_textDoc, nullptr, this, nullptr);
    if (m_layout)
        disconnect(m_layout, nullptr, this, nullptr);

    m_textDoc = m_quickDoc ? m_quickDoc->textDocument() : nullptr;
    m_layout = m_textDoc ? m_textDoc->documentLayout() : nullptr;

    if (m_textDoc) {
        connect(m_textDoc, &QTextDocument::contentsChanged, this, [this] {
            syncLineCount();
            update();
        });
        connect(m_textDoc, &QTextDocument::documentLayoutChanged, this, [this] {
            refreshConnections();
            update();
        });
    }
    if (m_layout) {
        connect(m_layout, &QAbstractTextDocumentLayout::documentSizeChanged, this, [this] {
            syncLineCount();
            update();
        });
        connect(m_layout, &QAbstractTextDocumentLayout::updateBlock, this, [this] { update(); });
    }
    syncLineCount();
}

void LineNumberGutter::syncLineCount() {
    const int nextCount = m_textDoc ? std::max(1, m_textDoc->blockCount()) : 1;
    if (nextCount != m_lineCount) {
        m_lineCount = nextCount;
        emit lineCountChanged();
    }
}

void LineNumberGutter::paint(QPainter *painter) {
    const qreal w = width();
    const qreal h = height();
    if (w <= 0 || h <= 0)
        return;

    if (m_backgroundColor.alpha() > 0)
        painter->fillRect(QRectF(0, 0, w, h), m_backgroundColor);

    // Crisp right divider separating gutter from editor content
    if (m_dividerColor.alpha() > 0) {
        painter->setPen(QPen(m_dividerColor, 1.0));
        painter->drawLine(QPointF(w - 0.5, 0), QPointF(w - 0.5, h));
    }

    if (!m_textDoc || !m_layout)
        return;

    QFont normalFont = m_font;
    normalFont.setBold(false);
    QFont activeFont = m_font;
    activeFont.setBold(true);

    const QFontMetricsF fm(normalFont);
    const qreal singleLineHeight = fm.height();
    const QTextBlock activeBlock = m_textDoc->findBlock(std::max(0, m_cursorPosition));
    const int activeBlockNum = activeBlock.isValid() ? activeBlock.blockNumber() : -1;

    // Ensure layout matches current document size before querying bounding rects.
    QTextBlock block = m_textDoc->firstBlock();
    while (block.isValid()) {
        if (block.isVisible()) {
            const QRectF rect = m_layout->blockBoundingRect(block);
            const qreal yTop = rect.top() + m_topPadding - m_scrollY;
            const qreal yBottom = yTop + rect.height();

            if (yBottom >= 0 && yTop <= h) {
                const bool isCurrent = (block.blockNumber() == activeBlockNum);
                painter->setFont(isCurrent ? activeFont : normalFont);
                QColor c = isCurrent ? m_activeColor : m_textColor;
                if (!isCurrent)
                    c.setAlphaF(c.alphaF() * 0.72);
                painter->setPen(c);

                const QString num = QString::number(block.blockNumber() + 1);
                const qreal lineH = std::max(singleLineHeight, std::min(rect.height(), singleLineHeight * 1.45));
                painter->drawText(QRectF(0, yTop, w - 9.0, lineH),
                                  Qt::AlignRight | Qt::AlignVCenter, num);
            } else if (yTop > h) {
                break;
            }
        }
        block = block.next();
    }
}
