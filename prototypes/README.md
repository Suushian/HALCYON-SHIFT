# ابزار آزمایشی مقایسهٔ DSP

این ابزارها آفلاین‌اند و به پلاگین متصل نیستند. CMake 3.22+ و اینترنت برای دریافت سه dependency با commit و hash ثابت نیاز است؛ شرایط آنها را قبل از استفاده و توزیع بررسی کنید. build با flag اختیاری:

```sh
cmake -S . -B build-dsp -DCMAKE_BUILD_TYPE=Release -DHALCYON_BUILD_DSP_PROTOTYPES=ON
cmake --build build-dsp --config Release --parallel 2
ctest --test-dir build-dsp -C Release --output-on-failure
```

Windows با Visual Studio: `-A x64` را به configure اضافه کنید. فایل‌های اجرایی در buildهای چندپیکربندی در `build-dsp/Release/` و در build تک‌پیکربندی در `build-dsp/` هستند.

- `variant_benchmark` مقایسهٔ آزمایشی تک‌موتور، نمونهٔ دو‌موتورهٔ Stereo Link و بانک چهارحالته را برای چهار نرخ هدف با بلوک ۱۲۸ نمونه و سینوس stereo گزارش می‌کند. ستون‌های میانگین، p99، بیشینه و تعداد عبور از مهلت، زمان دیواری همان اجرا هستند، نه تضمین deadline یا معیار کیفیت؛ در شرایط واقعی میزبان و چند نمونه جداگانه تکرار شود. `--smoke` فقط اجرای کوتاه سلامت است. برای نمونه از `--block 64 --pitch -7 --formant` می‌توان برای تغییر اندازهٔ بلوک، pitch و Formant استفاده کرد؛ بازهٔ pitch برابر −13 تا +13 و بازهٔ بلوک ۱ تا ۴۰۹۶ است.
- `pitch_probe --smoke`: بررسی سریع فقط برای سلامت اجرا، نه گیت کیفیت؛ `pitch_probe` بدون آرگومان CSV کامل تست sine را به stdout می‌دهد. مقادیر timing را در ماشین و شرایط مناسب تکرار کنید.
- `pitch_render <signalsmith|rubberband|rubberband-medium> <input.wav> <output.wav> <semitones> [--formant] [--apart]`: رندر آفلاین با طول برابر ورودی، صدای ورودی WAV غیر فشرده PCM 16-bit، mono/stereo و 8–192 kHz؛ دامنهٔ تغییر −13 تا +13، شامل اعشار. فایل خروجی نباید از قبل وجود داشته باشد. تأخیر اولیهٔ گزارش‌شده حذف و در پایان silence اضافه می‌شود؛ تراز واقعی باید جداگانه بررسی شود. خروجی 16-bit است و نمونه‌های خارج از ±1 کلیپ می‌شوند؛ برای مقایسه از headroom مناسب استفاده شود. Metadata منتقل نمی‌شود. فقط برای Rubber Band، `--formant` حالت حفظ Formant و `--apart` پردازش جداگانهٔ کانال‌ها را انتخاب می‌کند؛ به‌طور پیش‌فرض Formant تغییر می‌کند و کانال‌ها linked هستند. این پرچم‌ها روی Signalsmith پشتیبانی نمی‌شوند و استفاده از آنها با آن موتور خطا می‌دهد. گزینهٔ `rubberband-medium` تنها برای مقایسهٔ پنجرهٔ Medium با `rubberband` (پنجرهٔ Short) اضافه شده و Mode محصول نیست؛ طول پنجره، کیفیت و صدای خروجی را باید جداگانه بررسی کرد. این رندر مستقل است و latency adapter پلاگین را مدل نمی‌کند.

مثال Windows در PowerShell (از پوشهٔ پروژه، فایل‌هایتان را با نام‌های خودتان جایگزین کنید):

```powershell
.\build-dsp\Release\pitch_render.exe signalsmith .\input.wav .\signalsmith-plus3.wav 3
.\build-dsp\Release\pitch_render.exe rubberband .\input.wav .\rubberband-plus3.wav 3
.\build-dsp\Release\pitch_render.exe rubberband-medium .\input.wav .\rubberband-medium-plus3.wav 3
.\build-dsp\Release\pitch_render.exe rubberband-medium .\input.wav .\medium-formant-apart.wav 3 --formant --apart
```

از فایل‌های دارای مجوز استفاده کنید؛ خروجی‌ها را در مخزن قرار ندهید. گزارش اکتشافی و محدودیت‌های آن در [گزارش](../reports/pitch-prototype-2026-12-08.md) آمده است.
