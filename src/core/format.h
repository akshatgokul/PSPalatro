#pragma once

// core/format.h — score/money display formatting (vanilla-style).

// Format a score for display: comma-grouped below 1e11 (e.g. "1,234,567"),
// scientific above (e.g. "1.23e12"). Never writes more than dst_size bytes.
void format_score(double value, char *dst, int dst_size);
