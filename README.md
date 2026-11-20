# memento
Battery-powered e-paper photo frame for the Inkplate 6COLOR: shuffled photo rotation, deep-sleep operation, and a captive-portal web UI for uploads without companion app.

## Build and test

The default PlatformIO build targets the application firmware. Run the native tests explicitly:

```sh
pio test -e native
pio run -e memento_app
pio run -e memento_poc
```

Run these commands sequentially because the environments share build metadata.
New files in `src/` must be added to the appropriate environment's `build_src_filter`.
