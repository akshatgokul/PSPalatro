#include "format.h"

// core/format.c

#include <stdio.h>
#include <stdbool.h>
#include <string.h>

void format_score(double value, char *dst, int dst_size)
{
    if (dst_size <= 0) return;

    char raw[64];

    double magnitude = value < 0 ? -value : value;

    if (magnitude >= 1e11)
    {
        // scientific, vanilla style: 1.23e12
        snprintf(raw, sizeof(raw), "%.2e", value);
        char *plus = strchr(raw, '+');
        if (plus != NULL)
        {
            // strip the exponent '+' ("1.23e+12" -> "1.23e12")
            char *dstp = plus;
            const char *src = plus + 1;
            while (*src != '\0') *dstp++ = *src++;
            *dstp = '\0';
        }
        snprintf(dst, dst_size, "%s", raw);
        return;
    }

    // comma-grouped integer display
    snprintf(raw, sizeof(raw), "%.0f", value);

    int len = (int)strlen(raw);
    bool negative = len > 0 && raw[0] == '-';
    int digits = negative ? len - 1 : len;

    int commas = digits > 3 ? (digits - 1) / 3 : 0;
    int out_len = len + commas;

    if (out_len >= dst_size)
    {
        snprintf(dst, dst_size, "%s", raw);
        return;
    }

    char *out = dst + out_len;
    *out-- = '\0';

    int written = 0;
    for (int i = len - 1; i >= 0; i--)
    {
        *out-- = raw[i];
        written++;
        if (i > (negative ? 1 : 0) && written % 3 == 0 && written < digits)
        {
            *out-- = ',';
        }
    }
}
