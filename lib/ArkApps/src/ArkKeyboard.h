#pragma once

namespace Apps {
inline const char* layout(bool caps, bool symbols) {
    if (symbols) return "1234567890" "!@#$%^&*()" "-_=+[]{}\\|" ";:'\",.<>/?";
    if (caps) return "1234567890" "QWERTYUIOP" "ASDFGHJKL~" "ZXCVBNM.-_";
    return "1234567890" "qwertyuiop" "asdfghjkl`" "zxcvbnm.-_";
}
} // namespace Apps
