#pragma once
#include <cassert>
#include <deque>
using QueueHandle_t = std::deque<uint8_t>*;
inline QueueHandle_t xQueueCreate(int n,int bytes) {
    assert(n==256 && bytes==1);
    static std::deque<uint8_t> data;
    return &data;
}
inline void xQueueReset(QueueHandle_t q) {q->clear();}
inline bool xQueueSend(QueueHandle_t q,const uint8_t* byte,int wait) {
    assert(!wait);
    if (q->size()==256) return false;
    q->push_back(*byte);
    return true;
}
inline bool xQueueReceive(QueueHandle_t q,uint8_t* byte,int wait) {
    assert(!wait);
    if (q->empty()) return false;
    *byte=q->front(); q->pop_front();
    return true;
}
inline int uxQueueMessagesWaiting(QueueHandle_t q) { return int(q->size()); }
