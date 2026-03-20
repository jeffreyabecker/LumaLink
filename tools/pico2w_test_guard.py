Import("env")


if env.get("PIOENV") == "pico2w":
    requested_test = env.get("PIOTEST_RUNNING_NAME")
    if requested_test and requested_test != "test_smoke":
        raise RuntimeError(
            f"The pico2w environment only supports the device smoke suite. Requested '{requested_test}', but only 'test_smoke' is valid. Use 'pio test -e native_simulator' for host-side suites."
        )