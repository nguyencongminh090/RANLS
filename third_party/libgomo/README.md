# libgomo

Unmodified build inputs from [libgomo 151bf43](https://github.com/nguyencongminh090/libgomo/tree/151bf43f5719aecdb979005db12bcbd2416db648)
under its [MIT license](LICENSE). To update, verify a checkout with
`RANLS_LIBGOMO_SOURCE_DIR` and export the same paths from that commit.

```sh
git -C "$checkout" archive "$revision" CMakeLists.txt cmake include src LICENSE |
    tar -xf - -C third_party/libgomo
```

The upstream project references its other adapters when configuring. Only
the private dependencies of `gomo::gomocup` build and link into RANLS.
RANLS profiles live under `src/engine/profiles`.
