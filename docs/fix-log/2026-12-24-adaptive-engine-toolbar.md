# Stable engine controls during analysis

With Vietnamese selected, a panel could fit the controls beside “Sẵn sàng”
but lose the captions beside “Đang phân tích”. Starting analysis moved
the Auto button under the pointer.

The toolbar measures the translated row and reserves space for the longer
running status while idle or paused. The buttons use the same horizontal
padding in both modes. All action captions now hide and return together,
including Reload and Settings.

The UIR-08 compact controls test loads the application stylesheet and
Vietnamese catalog. At one pixel below the measured width of the full
row it checks that the captions stay hidden across the transition. The
Release build was also checked with the mock engine in both themes.
