"""Check CubeMX inputs, generated code and the effective firmware build."""
import argparse
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def read(name):
    return (ROOT / name).read_text(encoding="utf-8-sig")


def check(database):
    errors = []

    def require(ok, message):
        if not ok:
            errors.append(message)

    ioc = dict(line.split("=", 1) for line in read("Watch.ioc").splitlines() if "=" in line)
    expected = {
        "ProjectManager.LibraryCopy": "0",
        "PB6.Signal": "I2C1_SCL", "PB7.Signal": "I2C1_SDA",
        "I2C1.ClockSpeed": "400000",
        "I2C1.DutyCycle": "I2C_DUTYCYCLE_2",
        "I2C1.I2C_Mode": "I2C_Fast",
        "RCC.APB1Freq_Value": "36000000",
        "RCC.SYSCLKFreq_VALUE": "72000000",
        "PA13.Signal": "SYS_JTMS-SWDIO", "PA14.Signal": "SYS_JTCK-SWCLK",
    }
    pins = {"PA7": "KEY_OK", "PB0": "KEY_DOWN", "PB10": "KEY_UP"}
    for pin, label in pins.items():
        expected[pin + ".Signal"] = "GPIO_Input"
        expected[pin + ".GPIO_Label"] = label
        expected[pin + ".GPIO_PuPd"] = "GPIO_PULLUP"

    spi = "SPI2" in ioc.values() or "MX_SPI2_Init" in read("Core/Src/main.c")
    if spi:
        pins["PB12"] = "FLASH_CS"
        expected.update({
            "PB12.Signal": "GPIO_Output", "PB12.GPIO_Label": "FLASH_CS",
            "PB12.PinState": "GPIO_PIN_SET", "PB13.Signal": "SPI2_SCK",
            "PB14.Signal": "SPI2_MISO", "PB15.Signal": "SPI2_MOSI",
            "SPI2.BaudRatePrescaler": "SPI_BAUDRATEPRESCALER_8",
        })
    for key, value in expected.items():
        require(ioc.get(key) == value, f"Watch.ioc needs {key}={value}")
    require({"ClockSpeed", "DutyCycle", "I2C_Mode"}.issubset(
        ioc.get("I2C1.IPParameters", "").split(",")),
        "Watch.ioc must persist the I2C1 speed, duty and mode parameters")
    require("RTC" not in ioc.values(), "WatchRTC must own RTC initialization")
    require(all(not re.search(r"USB|(?:U|US)ART", value)
                for key, value in ioc.items() if re.fullmatch(r"Mcu\.IP\d+", key)),
            "USB and UART peripherals must remain disabled")
    require(not any(key.startswith(("USB_DEVICE.", "NVIC.USB_", "PA11.", "PA12.", "RCC.USBPrescaler"))
                    for key in ioc), "USB settings must be absent and PA11/PA12 unassigned")

    def code(path):
        return re.sub(r"/\*.*?\*/|//[^\n]*", "", read(path), flags=re.S)

    header = code("Core/Inc/main.h")
    i2c = code("Core/Src/i2c.c")
    for field, value in (("ClockSpeed", "400000"), ("DutyCycle", "I2C_DUTYCYCLE_2")):
        require(re.findall(rf"\bhi2c1\.Init\.{field}\s*=\s*([^;]+);", i2c) == [value],
                f"i2c.c needs hi2c1.Init.{field} = {value}")
    require(re.search(r"\bGPIO_InitStruct\.Mode\s*=\s*GPIO_MODE_AF_OD\s*;", i2c),
            "i2c.c needs alternate-function open-drain GPIO")
    for path in ("Core/Src/main.c", "Core/Src/freertos.c", "Core/Src/stm32f1xx_it.c"):
        require(not re.search(r"MX_USB_DEVICE_Init|RCC_PERIPHCLK_USB|HAL_PCD_|USB_LP_CAN1_RX0_IRQHandler",
                              code(path)), f"{path} must not initialize or handle USB")
    for pin, label in pins.items():
        for suffix, value in (("Pin", "GPIO_PIN_" + pin[2:]), ("GPIO_Port", "GPIO" + pin[1])):
            macro = label + "_" + suffix
            require(re.search(rf"^\s*#\s*define\s+{macro}\s+{value}\b", header, re.M),
                    f"main.h needs {macro} {value}")
    # BSP-011 exercises the actual MX_GPIO_Init, including clocks, mode and pull.
    calls = {
        "Core/Src/main.c": ["MX_GPIO_Init", "MX_I2C1_Init", "MX_FREERTOS_Init"],
        "Core/Src/freertos.c": ["WatchApp_Init", "WatchApp_Wait", "WatchApp_Step"],
        "App/WatchApp.c": ["KeyInput_Start", "KeyInput_Receive", "OLED_Init", "WatchRTC_Init"],
        "App/KeyInput.c": ["xQueueCreateStatic", "xTaskCreateStatic", "BSP_Key_Read"],
    }
    if spi:
        calls["Core/Src/main.c"].append("MX_SPI2_Init")
    for path, names in calls.items():
        source = re.sub(r"\bvoid\s+\w+\s*\(\s*void\s*\)\s*;", "", code(path))
        for name in names:
            require(re.search(rf"\b{name}\s*\(", source), f"{path} missing {name}")

    conf = code("Core/Inc/stm32f1xx_hal_conf.h")
    require(not re.search(r"#\s*define\s+HAL_(?:PCD|HCD|UART|USART)_MODULE_ENABLED\b", conf),
            "USB and UART HAL modules must be disabled")
    for module in ["GPIO", "I2C"] + (["SPI"] if spi else []):
        require(re.search(rf"#\s*define\s+HAL_{module}_MODULE_ENABLED\b", conf), module)
    sources = ["WatchRTC.c", "BSP_Key.c", "KeyInput.c", "WatchApp.c", "Button.c",
               "OLED.c", "gpio.c", "freertos.c", "i2c.c"]
    if spi:
        sources.extend(["spi.c", "stm32f1xx_hal_spi.c"])
    for driver in ("stm32f1xx_hal_rtc", "stm32f1xx_hal_rtc_ex"):
        sources.append(driver + ".c")
        for folder, ext in (("Inc", "h"), ("Src", "c")):
            path = ROOT / "Drivers/STM32F1xx_HAL_Driver" / folder / f"{driver}.{ext}"
            require(path.is_file() and path.stat().st_size, f"missing {path}")

    if database:
        entries = json.loads(database.read_text(encoding="utf-8"))
        for entry in entries:
            command = entry.get("command", " ".join(entry.get("arguments", [])))
            require(not re.search(r"USB_DEVICE|STM32_USB_Device_Library|Components[/\\]Log|"
                                  r"stm32f1xx_(?:hal_(?:pcd|hcd|uart|usart)|ll_usb)|"
                                  r"-DHAL_(?:PCD|HCD|UART|USART)_MODULE_ENABLED",
                                  f"{entry['file']} {command}", re.I),
                    f"{entry['file']}: USB, UART or logging build dependency")
        for name in sources:
            matches = [e for e in entries if Path(e["file"]).name == name]
            require(len(matches) == 1, f"{name}: expected one compile command, found {len(matches)}")
            if name in ("WatchRTC.c", "stm32f1xx_hal_rtc.c", "stm32f1xx_hal_rtc_ex.c"):
                for entry in matches:
                    require(re.search(r"#\s*define\s+HAL_RTC_MODULE_ENABLED\b", conf)
                            or "-DHAL_RTC_MODULE_ENABLED" in entry["command"], f"{name}: RTC disabled")
    if errors:
        raise SystemExit("\n".join(errors))
    print("CubeMX configuration OK", "(compile commands checked)" if database else "(source only)")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("database", nargs="?", type=Path, help="firmware compile_commands.json")
    check(parser.parse_args().database)
