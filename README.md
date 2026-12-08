# HALCYON SHIFT — مستندات پروژه

پلاگین تغییر زیر و بمی با کاراکتر وینتیجِ ظریف. هدف نخست، VST3 روی Windows x64 و آزمون واقعی در FL Studio 2026 است. نام محصول کاری است و باید پیش از انتشار از نظر حقوقی بررسی شود.

**وضعیت:** توسعهٔ نسخهٔ کامل، مرحلهٔ نخست. VST3 آزمایشی با یک موتور pitch موقت در حال توسعه است؛ کاربر گزارش داده پوسته و تست پیشنهادی نسخهٔ جدید بدون مشکل کار کرده‌اند؛ ارزیابی گستردهٔ شنیداری و میزبان هنوز لازم است.

## مستندات

- [تعریف محصول و دامنه](product-spec.md)
- [مشخصات فنی DSP و جدول مرجع پارامترها](dsp-technical-spec.md)
- [طراحی بصری و رفتار رابط](visual-design.md)
- [طرح آزمون و معیارهای پذیرش](qa-test-plan.md)
- [نقشهٔ راه](roadmap.md)
- [گزارش پیشرفت فازها و adapter](reports/realtime-adapter.md)
- [گزارش مدیریت preset](reports/preset-phase.md)
- [گزارش reset و tail](reports/reset-and-tail.md)
- [منابع و ملاحظات حقوقی](references.md)
- [تصمیم‌ها، ابهامات رفع‌شده و موارد باز](decisions.md)
- [تصویر مرجع منتخب](visual-reference/vintage-shifter-concept-01.png)

تصویر concept art است و مرجع زبان بصری، نه تصویر یک محصول کارکردی یا الزام پیکسل‌به‌پیکسل. متن و کنترل‌های آن الزاماً مشخصات قابلیت‌ها نیستند.

## نحوهٔ خواندن

جدول پارامترها در مشخصات DSP مرجع واحد نام‌ها، دامنه‌ها و مقادیر پیشنهادی است. «پیشنهادی» یعنی نیازمند تأیید یا آزمون؛ فازها مراحل ساخت نسخهٔ کامل‌اند، نه انتشار یک MVP. هیچ کنترل یا حالتی نباید به‌صورت قابلیت عملیاتی عرضه شود مگر DSP، automation، ذخیره/بازیابی، UI و آزمون آن تکمیل شده باشد. طراحی الگوریتم، مجوزها و آستانه‌های نهایی کارایی هنوز تصمیم باز هستند.

## شروع توسعه و آزمون

[نقشهٔ راه فازبندی‌شده](roadmap.md) هدف نسخهٔ کامل را مشخص می‌کند. کد فعلی `src/OutputStage.*` یک جزء مستقل برای ترکیب سیگنال، gain خروجی و bypass با ramp است؛ نه پلاگین و نه یک pitch shifter. این جزء سه ورودیِ raw dry، dry با input gain و wet دریافت می‌کند؛ مصرف‌کننده باید gain ورودی هموار و یکسان را پیش از موتور و در مسیر dry اعمال کند. اتصال کامل و هماهنگی automation هنوز پیاده‌سازی نشده و این کد برای انتشار آماده نیست.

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

خروجی مورد انتظار در `build/HalcyonShift_artefacts/Release/VST3/` است. این نسخهٔ **توسعه‌ای** موتور موقت Rubber Band و کنترل‌های Pitch، Fine، Formant، Mix، Character، Stereo Width، Input، Output و Bypass دارد؛ رابط اختصاصی اولیه و ذخیره/بارگذاری فایل preset دارد، اما mode و طراحی نهایی را ندارد. کیفیت، latency در automation و رفتار میزبان هنوز تأیید نشده و نسخه برای تولید نهایی آماده نیست. ساخت Release و آزمون‌های خودکار روی Windows در [اجرای CI](https://github.com/Suushian/HALCYON-SHIFT/actions/runs/48092745645) برای کامیت `6b1a3ad` موفق بوده و خروجی آزمایشی همان‌جا در artifacts موجود است؛ کاربر گزارش داده پوسته در FL Studio تست شده و کار کرده است؛ موارد دقیق آزمون هنوز ثبت نشده‌اند. workflow ویندوز در `.github/workflows/windows.yml` تعریف شده است.

پوسته به JUCE 8.0.12 (commit ثابت با SHA-256) وابسته است؛ JUCE طبق مجوز خودش AGPLv3 یا مجوز تجاری دارد. صاحب پروژه استفادهٔ شخصی را اولویت داده است، اما شرایط وابستگی‌ها همچنان برقرار است. نسخهٔ دقیق مجوز پروژه و سازگاری آن با وابستگی‌ها پیش از توزیع باید تعیین شود؛ تا افزودن مجوز، این ریپو دارای مجوز نهایی تلقی نمی‌شود. این آزمون‌ها اجرای VST3 در FL Studio را تأیید نمی‌کنند.

ابزارهای رندر و سنجش آفلاین دو موتور در [prototypes/README.md](prototypes/README.md) و نتایج اولیه در [گزارش DSP](reports/pitch-prototype-2026-12-08.md) هستند؛ Rubber Band برای ادغام آزمایشی انتخاب شده و انتخاب نهایی منوط به آزمون شنیداری است.
