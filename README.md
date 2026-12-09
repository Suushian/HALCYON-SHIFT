# HALCYON SHIFT — مستندات پروژه

پلاگین تغییر زیر و بمی با کاراکتر وینتیجِ ظریف. هدف نخست، VST3 روی Windows x64 و آزمون واقعی در FL Studio 2026 است. نام محصول کاری است و باید پیش از انتشار از نظر حقوقی بررسی شود.

**وضعیت:** VST3 توسعه‌ای شامل کنترل‌های اصلی، Transient Mode و Stereo Link آزمایشی است. تست خودکار جایگزین ارزیابی شنیداری، کارایی و آزمون کامل FL Studio نیست؛ محصول هنوز آمادهٔ انتشار نیست.

## مستندات

- [تعریف محصول و دامنه](product-spec.md)
- [مشخصات فنی DSP و جدول مرجع پارامترها](dsp-technical-spec.md)
- [طراحی بصری و رفتار رابط](visual-design.md)
- [طرح آزمون و معیارهای پذیرش](qa-test-plan.md)
- [نقشهٔ راه](roadmap.md)
- [گزارش پیشرفت فازها و adapter](reports/realtime-adapter.md)
- [گزارش مدیریت preset](reports/preset-phase.md)
- [گزارش reset و tail](reports/reset-and-tail.md)
- [گزارش Transient Mode](reports/transient-mode.md) و [Stereo Link](reports/stereo-link.md)
- [بهبود آزمایشی Pitch صفر و Character](reports/quality-and-character.md) و [موتور Precision](reports/precision-engine.md)
- [گزارش فاز ۱: معیارها، انتخاب موتور و گیت‌های باز](reports/phase-1-engine-selection.md)
- [راهنمای آزمون FL Studio](reports/fl-studio-validation.md)
- [منابع و ملاحظات حقوقی](references.md)
- [تصمیم‌ها، ابهامات رفع‌شده و موارد باز](decisions.md)
- [تصویر مرجع منتخب](visual-reference/vintage-shifter-concept-01.png)

تصویر concept art است و مرجع زبان بصری، نه تصویر یک محصول کارکردی یا الزام پیکسل‌به‌پیکسل. متن و کنترل‌های آن الزاماً مشخصات قابلیت‌ها نیستند.

## نحوهٔ خواندن

جدول پارامترها در مشخصات DSP مرجع واحد نام‌ها، دامنه‌ها و مقادیر پیشنهادی است. «پیشنهادی» یعنی نیازمند تأیید یا آزمون؛ فازها مراحل ساخت نسخهٔ کامل‌اند، نه انتشار یک MVP. هیچ کنترل یا حالتی نباید به‌صورت قابلیت عملیاتی عرضه شود مگر DSP، automation، ذخیره/بازیابی، UI و آزمون آن تکمیل شده باشد. طراحی الگوریتم، مجوزها و آستانه‌های نهایی کارایی هنوز تصمیم باز هستند.

## شروع توسعه و آزمون

[نقشهٔ راه فازبندی‌شده](roadmap.md) هدف نسخهٔ کامل و گیت‌های باز را مشخص می‌کند. کد پلاگین در `plugin/` و اجزای پردازش در `src/` قرار دارند. تست مستقل زیر فقط OutputStage را می‌سنجد و آزمون پلاگین یا میزبان نیست.

آزمون روی Linux با کامپایلر C++17:

```sh
c++ -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc src/OutputStage.cpp tests/OutputStageTests.cpp -o /tmp/halcyon-tests
/tmp/halcyon-tests
```

یا با CMake نسخهٔ 3.22 یا جدیدتر، روی Windows از Developer Command Prompt:

```sh
cmake -S . -B build
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

### پوستهٔ آزمایشی VST3 در Windows

Visual Studio 2022 با Desktop development with C++، CMake نسخهٔ 3.22 یا جدیدتر، و دسترسی اینترنت برای دریافت JUCE لازم‌اند:

```sh
cmake -S . -B build -A x64 -DHALCYON_BUILD_PLUGIN=ON
cmake --build build --config Release --parallel 2
ctest --test-dir build -C Release --output-on-failure
```

خروجی اصلی در `build/HalcyonShift_artefacts/Release/VST3/` و نسخهٔ جداگانهٔ Precision در `build/HalcyonShiftPrecision_artefacts/Release/VST3/` است. Precision تأخیر حدود ۲۷۵ ms دارد و با شناسهٔ متفاوت از پروژه‌های قبلی نصب می‌شود؛ [جزئیات و محدودیت‌ها](reports/precision-engine.md). نسخهٔ **توسعه‌ای** دارای Pitch، Fine، Formant، Mix، Character، Stereo Width، Stereo Link، Transient Mode، Input، Output و Bypass و ذخیره/بارگذاری preset است. Transient Mode شکل‌دهی پس از pitch است، نه الگوریتم‌های مستقل pitch؛ Stereo Link در استریو دو موتور هم‌زمان اجرا می‌کند. کیفیت شنیداری، کارایی، رفتار automation و پروژه در میزبان باید مطابق [راهنمای آزمون](reports/fl-studio-validation.md) تأیید شوند. این نسخه آمادهٔ تولید نهایی نیست.

[Windows CI موتور Precision و نسخهٔ اصلی](https://github.com/Suushian/HALCYON-SHIFT/actions/runs/48315752343) بر روی commit `50fa89e` موفق بود و هر دو VST3 توسعه‌ای را به‌عنوان artifact آپلود کرده است. برای دانلود باید وارد GitHub شد؛ `HalcyonShift.vst3` را با ساختار پوشه‌اش در مسیر VST3 ویندوز نصب و در FL Studio اسکن کنید. آزمون قبلی کاربر مربوط به نسخهٔ پیش از Stereo Link و Transient Mode بوده است. workflow در `.github/workflows/windows.yml` تعریف شده است.

پوسته به JUCE 8.0.12 (commit ثابت با SHA-256) وابسته است؛ JUCE طبق مجوز خودش AGPLv3 یا مجوز تجاری دارد. صاحب پروژه استفادهٔ شخصی را اولویت داده است، اما شرایط وابستگی‌ها همچنان برقرار است. نسخهٔ دقیق مجوز پروژه و سازگاری آن با وابستگی‌ها پیش از توزیع باید تعیین شود؛ تا افزودن مجوز، این ریپو دارای مجوز نهایی تلقی نمی‌شود. این آزمون‌ها اجرای VST3 در FL Studio را تأیید نمی‌کنند.

ابزارهای رندر و سنجش آفلاین دو موتور در [prototypes/README.md](prototypes/README.md) و نتایج اولیه در [گزارش DSP](reports/pitch-prototype-2026-12-08.md) هستند؛ Rubber Band برای ادغام آزمایشی انتخاب شده و انتخاب نهایی منوط به آزمون شنیداری است.
