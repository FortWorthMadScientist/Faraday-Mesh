#pragma once
namespace forge {
constexpr int ListTop = 42, ListBottom = 195, RowHeight = 38;
inline int listMaxScroll(unsigned count) {
    int extra = int(count) * RowHeight - (ListBottom - ListTop);
    return extra > 0 ? extra : 0;
}
inline int listDragOffset(int startOffset, int startY, int currentY, unsigned count) {
    int offset = startOffset + startY - currentY;
    return offset < 0 ? 0 : offset > listMaxScroll(count) ? listMaxScroll(count) : offset;
}
inline int listRowAt(int y, int offset, unsigned count) {
    if (y < ListTop || y >= ListBottom || offset < 0) return -1;
    int row = (y - ListTop + offset) / RowHeight;
    return row < int(count) ? row : -1;
}
}
