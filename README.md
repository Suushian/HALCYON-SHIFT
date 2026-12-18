# HALCYON SHIFT — مستندات پروژه

پلاگین تغییر زیر و بمی با کاراکتر وینتیجِ ظریف، ساختهٔ **SUSHIAN**. هدف نخست VST3 روی Windows x64 و استفاده در FL Studio است. نام محصول پیش از توزیع عمومی باید از نظر حقوقی بررسی شود.

**نسخهٔ پایدار:** ۱٫۰٫۰ — [بیلد ویندوز x64 (VST3)](https://github.com/Suushian/HALCYON-SHIFT/releases/tag/v1.0.0).

**وضعیت:** جمع‌بندی فاز نهایی برای استفادهٔ شخصی؛ نام محصول **HALCYON SHIFT** و سازنده **SUSHIAN** است. صاحب پروژه کیفیت صدا و موتور را در پروژه‌های آزمایش‌شده خوب گزارش کرده است. فقط موتور اصلی Rubber Band در محصول است؛ Precision و Hybrid وارد محصول نشده‌اند. سازگاری پروژه‌های قدیمی، نام جدید، PDC، مصرف CPU و جزئیات رابط در نسخهٔ جدید هنوز به تأیید FL Studio نیاز دارند و تست خودکار معادل تأیید همهٔ میزبان‌ها یا مجوز توزیع نیست.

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
- [بهبود آزمایشی Pitch صفر و Character](reports/quality-and-character.md)
- [تصمیم موتور اصلی و وضعیت فاز انتخاب](reports/main-engine-decision.md)
- [گزارش فاز ۱: معیارها، انتخاب موتور و گیت‌های باز](reports/phase-1-engine-selection.md)
- [نصب و مهاجرت نسخهٔ جدید](INSTALL.md)
- [گزارش فاز نهایی و نتیجهٔ آزمون‌ها](reports/final-polish-2026-12-08.md)
- [بهینه‌سازی مصرف موتورها](reports/resource-optimization-2026-12-18.md)
- [موتور تنبل و پنجرهٔ بازگشت به صفر](reports/lazy-engine-and-settle-2026-12-18.md)
- [کاهش CPU هنگام حرکت ناب](reports/cpu-spike-2026-12-18.md)
- [اسکن باگ و اصلاح‌ها](reports/bug-scan-2026-12-18.md)
- [منوهای تم‌دار و انیمیشن باز/بسته](reports/themed-menus-2026-12-18.md)
- [رفع باگ باز نشدن دوبارهٔ منو](reports/menu-reopen-fix-2026-12-18.md)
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

### ساخت VST3 در Windows

Visual Studio 2022 با Desktop development with C++، CMake نسخهٔ 3.22 یا جدیدتر، و دسترسی اینترنت برای دریافت JUCE لازم‌اند:

```sh
cmake -S . -B build -A x64 -DHALCYON_BUILD_PLUGIN=ON
cmake --build build --config Release --parallel 2
ctest --test-dir build -C Release --output-on-failure
```

خروجی تنها VST3 محصول در `build/HalcyonShift_artefacts/Release/VST3/` است. نسخهٔ فعلی دارای Pitch، Fine، Formant، Mix، Character، Stereo Width، Stereo Link، Transient Mode، Input، Output و Bypass و ذخیره/بارگذاری preset است. Transient Mode شکل‌دهی پس از pitch است، نه الگوریتم‌های مستقل pitch؛ Stereo Link در استریو دو موتور هم‌زمان اجرا می‌کند. آزمون‌های انجام‌شدهٔ صاحب پروژه محدود به پروژه‌هایی هستند که خودش امتحان کرده؛ رفتار نسخهٔ جدید و سازگاری پروژه‌ها و automation هنوز باید مطابق [راهنمای آزمون](reports/fl-studio-validation.md) بررسی شوند.

ساخت‌های جدید [Windows CI](https://github.com/Suushian/HALCYON-SHIFT/actions/workflows/windows.yml) فقط VST3 اصلی را به‌عنوان محصول آپلود می‌کنند. برای دانلود artifact ممکن است ورود به GitHub لازم باشد؛ `HALCYON SHIFT.vst3` را با کل ساختار پوشه نصب کنید. نام بسته با نسخهٔ قدیمی فرق دارد؛ برای جلوگیری از دو کپی با شناسهٔ یکسان، پیش از اسکن [راهنمای مهاجرت](INSTALL.md) را بخوانید. workflow در `.github/workflows/windows.yml` تعریف شده است.

پوسته به JUCE 8.0.12 (commit ثابت با SHA-256) وابسته است؛ JUCE طبق مجوز خودش AGPLv3 یا مجوز تجاری دارد. صاحب پروژه استفادهٔ شخصی را اولویت داده است، اما شرایط وابستگی‌ها همچنان برقرار است. نسخهٔ دقیق مجوز پروژه و سازگاری آن با وابستگی‌ها پیش از توزیع باید تعیین شود؛ تا افزودن مجوز، این ریپو دارای مجوز نهایی تلقی نمی‌شود. این آزمون‌ها اجرای VST3 در FL Studio را تأیید نمی‌کنند.

ابزارهای تحقیقاتی قبلی در [prototypes/README.md](prototypes/README.md) فقط برای بازتولید تاریخی نگه داشته شده‌اند؛ هدف محصول فقط موتور اصلی است. بررسی تکمیلی کیفیت و عملکرد در منابع و شرایط دیگر همچنان ارزشمند است.
