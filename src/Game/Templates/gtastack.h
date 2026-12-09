#pragma once

#include "../Core/dma.h"

template <typename T, int SIZE>
class CStack
{
public:
    CStack()
        : m_posn(0)
    {
    }

    void push(const T &item);

    int32 size() { return SIZE; }
    int32 used() { return m_posn; }

    const T &pop();

private:
    T m_array[SIZE];  // 0x0
    int32 m_posn;  // 0x40
};

// push and pop are the PS2's own functions: CMemoryMgr::PushMemId and PopMemId call them (0x101D00, 0x101D30)
template <typename T, int SIZE>
void CStack<T, SIZE>::push(const T &item)
{
    m_array[m_posn] = item;
    m_posn++;
}

template <typename T, int SIZE>
const T &CStack<T, SIZE>::pop()
{
    m_posn--;
    return m_array[m_posn];
}
