/* Three digits from B50 imply enabled. B51 adds a fourth digit, 0/1. */
#define STAMP_DISABLED 0x40u

IMG_FN static u32 stamp_settings_decode(const u8 *data, u32 length)
{
    if (length && data[length - 1u] == '\n') {
        --length;
        if (length && data[length - 1u] == '\r') --length;
    }
    if ((length != 3u && length != 4u) || data[0] < '1' || data[0] > '5' ||
        data[1] < '0' || data[1] > '3' || (data[2] != '0' && data[2] != '1') ||
        (length == 4u && data[3] != '0' && data[3] != '1'))
        return 0u;
    return (data[0] - '0') | ((u32)(data[1] - '0') << 3) |
           ((u32)(data[2] - '0') << 5) |
           (length == 4u && data[3] == '0' ? STAMP_DISABLED : 0u);
}

IMG_FN static void stamp_settings_encode(u32 value, u8 *data)
{
    data[0] = '0' + (value & 7u);
    data[1] = '0' + ((value >> 3) & 3u);
    data[2] = '0' + ((value >> 5) & 1u);
    data[3] = value & STAMP_DISABLED ? '0' : '1';
}
