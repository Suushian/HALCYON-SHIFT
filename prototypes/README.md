# ابزار آزمایشی مقایسهٔ DSP

**سابقهٔ تحقیق:** به تصمیم صاحب پروژه، موتور اصلی حفظ شده و آزمایش‌های Precision و Hybrid دیگر برنامهٔ محصول نیستند. ابزارهای مقایسه صرفاً برای بازتولید نتایج پیشین نگه داشته شده‌اند، در VST3 اصلی استفاده نمی‌شوند و بستهٔ محصول نیستند.

این ابزارها آفلاین‌اند و به پلاگین متصل نیستند. CMake 3.22+ و اینترنت برای دریافت سه dependency با commit و hash ثابت نیاز است؛ شرایط آنها را قبل از استفاده و توزیع بررسی کنید. build با flag اختیاری:

```sh
cmake -S . -B build-dsp -DCMAKE_BUILD_TYPE=Release -DHALCYON_BUILD_DSP_PROTOTYPES=ON
cmake --build build-dsp --config Release --parallel 2
ctest --test-dir build-dsp -C Release --output-on-failure
```

Windows با Visual Studio: `-A x64` را به configure اضافه کنید. فایل‌های اجرایی در buildهای چندپیکربندی در `build-dsp/Release/` و در build تک‌پیکربندی در `build-dsp/` هستند.

- `variant_benchmark` مقایسهٔ آزمایشی تک‌موتور، نمونهٔ دو‌موتورهٔ Stereo Link و بانک چهارحالته را برای چهار نرخ هدف با بلوک ۱۲۸ نمونه و سینوس stereo گزارش می‌کند. ستون‌های میانگین، p99، بیشینه و تعداد عبور از مهلت، زمان دیواری همان اجرا هستند، نه تضمین deadline یا معیار کیفیت؛ در شرایط واقعی میزبان و چند نمونه جداگانه تکرار شود. `--smoke` فقط اجرای کوتاه سلامت است. برای نمونه از `--block 64 --pitch -7 --formant` می‌توان برای تغییر اندازهٔ بلوک، pitch و Formant استفاده کرد؛ بازهٔ pitch برابر −13 تا +13 و بازهٔ بلوک ۱ تا ۴۰۹۶ است.
- `pitch_probe --smoke`: بررسی سریع فقط برای سلامت اجرا، نه گیت کیفیت؛ `pitch_probe` بدون آرگومان CSV کامل تست sine را به stdout می‌دهد. مقادیر timing را در ماشین و شرایط مناسب تکرار کنید.
- `pitch_render <signalsmith|signalsmith-precision|rubberband|rubberband-medium> <input.wav> <output.wav> <semitones> [--formant] [--apart]`: رندر آفلاین با طول برابر ورودی، صدای ورودی WAV غیر فشرده PCM 16-bit، mono/stereo و 8–192 kHz؛ دامنهٔ تغییر −13 تا +13، شامل اعشار. فایل خروجی نباید از قبل وجود داشته باشد. تأخیر اولیهٔ گزارش‌شده حذف و در پایان silence اضافه می‌شود؛ تراز واقعی باید جداگانه بررسی شود. خروجی 16-bit است و نمونه‌های خارج از ±1 کلیپ می‌شوند؛ برای مقایسه از headroom مناسب استفاده شود. Metadata منتقل نمی‌شود. فقط برای Rubber Band، `--formant` حالت حفظ Formant و `--apart` پردازش جداگانهٔ کانال‌ها را انتخاب می‌کند؛ به‌طور پیش‌فرض Formant تغییر می‌کند و کانال‌ها linked هستند. این پرچم‌ها روی Signalsmith پشتیبانی نمی‌شوند و استفاده از آنها با آن موتور خطا می‌دهد. گزینهٔ `signalsmith-precision` از پنجرهٔ ۲۴۰ ms و hop حدود ۳۰ ms استفاده می‌کند؛ برای سنجش عددی مستقل است و adapter پلاگین را مدل نمی‌کند. `rubberband-medium` تنها برای مقایسهٔ پنجرهٔ Medium با `rubberband` (پنجرهٔ Short) اضافه شده و Mode محصول نیست؛ طول پنجره، کیفیت و صدای خروجی را باید جداگانه بررسی کرد. این رندر مستقل است و latency adapter پلاگین را مدل نمی‌کند.

مثال Windows در PowerShell (از پوشهٔ پروژه، فایل‌هایتان را با نام‌های خودتان جایگزین کنید):

```powershell
.\build-dsp\Release\pitch_render.exe signalsmith .\input.wav .\signalsmith-plus3.wav 3
.\build-dsp\Release\pitch_render.exe rubberband .\input.wav .\rubberband-plus3.wav 3
.\build-dsp\Release\pitch_render.exe rubberband-medium .\input.wav .\rubberband-medium-plus3.wav 3
.\build-dsp\Release\pitch_render.exe rubberband-medium .\input.wav .\medium-formant-apart.wav 3 --formant --apart
```

از فایل‌های دارای مجوز استفاده کنید؛ خروجی‌ها را در مخزن قرار ندهید. گزارش اکتشافی و محدودیت‌های آن در [گزارش](../reports/pitch-prototype-2026-12-08.md) آمده است.

### بررسی طیفی محدود موتورهای Pitch

`pitch_quality_probe.py` به Python و NumPy جداگانه نیاز دارد و سه سیگنال مصنوعی mono را با چهار تنظیم موتور با ابزار ساخته‌شدهٔ `pitch_render` در 48 kHz رندر می‌کند؛ روی نمونه‌های شخصی یا پروژهٔ کاربر اجرا نمی‌شود. مثال:

```sh
python prototypes/pitch_quality_probe.py build-dsp/pitch_render > pitch-quality.csv
```

روی Windows مسیر executable معمولاً `build-dsp/Release/pitch_render.exe` است. ستون residual، نسبت توان بیرون از نوارهای ±4 Hz اطراف فرکانس‌های مورد انتظار به توان کل خروجی است، در ثانیهٔ سوم رندر با پنجرهٔ Hann. عدد منفی‌تر فقط در همین معیار به معنی انرژی کمتر بیرون آن نوارهاست، نه کیفیت شنیداری بهتر؛ مدولاسیون، تغییر فرکانس و خطای کوک هم می‌توانند در residual شمرده شوند. این آزمون PCM16 و موتور مستقل را می‌سنجد، نه مسیر پلاگین، automation، Formant، استریو، transient یا latency واقعی. [نتیجهٔ اکتشافی](../reports/pitch-quality-synthetic.csv) نمونه‌ای از اجراست و نباید جای listening test را بگیرد.

### نمونهٔ پژوهشی جداسازی STN (فقط آفلاین)

`stn_decomposition.py` یک آزمایش NumPy از maskهای نرم سینوسی، transient و noise است، **نه pitch shifter و نه بخشی از VST3**. نسبت به مقاله دو median سادهٔ زمانی/فرکانسی، پنجرهٔ STFT و mask مشترک کانال‌ها به کار می‌رود؛ پیاده‌سازی کامل مقاله یا الگوریتم Waves نیست. در median زمانی فقط frame فعلی و قبلی استفاده می‌شوند، اما خود پنجرهٔ STFT تأخیر دارد؛ این تابع فایل را کامل در حافظه پردازش می‌کند و برای callback مناسب نیست. فقط بازترکیب بدون تغییر شاخه‌ها تست شده؛ تخصیص درست مؤلفه‌ها یا کیفیت بعد از pitch shifting اثبات نشده است.

```sh
python -m pip install numpy
python tests/test_stn_decomposition.py
```

[گزارش تحقیق، نتایج و موانع اتصال](../reports/soundshifter-research-stn.md) را ببینید. نمونه‌های وکال، ساز، درام و موسیقی واقعی برای مقایسهٔ شنیداری لازم‌اند.


### آزمون شنیداری کور بانک‌های واقعی pitch

`pitch_render` اکنون دو گزینهٔ `main-bank` و `precision-bank` را هم دارد. اینها از همان کلاس‌های بانک pitch پلاگین استفاده می‌کنند و `--formant` و `--apart` در هر دو قابل استفاده‌اند، اما **کل processor/VST3 نیستند**: Character، gain، Mix، Width، Transient Mode و automation در آنها اعمال نمی‌شود. تأخیر ثابت حذف و خروجی به طول ورودی بریده می‌شود؛ انتهای tail و اختلاف phase/latency واقعی جداگانه در میزبان بررسی شود. قالب PCM16 ممکن است clip کند؛ ابزار در این حالت هشدار می‌دهد و برای مقایسه باید ورودی را کم‌سطح‌تر کرد.

`blind_ab.py` با Python 3 استاندارد و executable `pitch_render` دو رندر با چینش تصادفی تولید می‌کند، سپس RMS کل فایل را با کم‌کردن صدای رندر بلندتر برابر می‌کند. یک فایل کلید جداگانه، نگاشت A/B را پس از گوش‌دادن آشکار می‌کند. از فایل PCM16 مجاز mono/stereo با طول ۱ تا ۳۰ ثانیه استفاده کنید؛ پوشهٔ خروجی باید جدید باشد. این ابزار در صورت clipping یا diagnostic موتور متوقف می‌شود. RMS معادل LUFS یا بلندی ادراکی نیست، پنجره‌بندی و هم‌ترازی ادراکی کامل نیست و نتیجه خودکار یا جایگزین گوش‌دادن کور نیست.

```powershell
python prototypes/blind_ab.py .\build-dsp\Release\pitch_render.exe .\vocal.wav .\blind-vocal-minus7 -7 --formant
python prototypes/blind_ab.py .\build-dsp\Release\pitch_render.exe .\stereo.wav .\blind-stereo-plus3 3 --apart
```

A.wav و B.wav را در شرایط یکسان و بدون نگاه‌کردن به `REVEAL_AFTER_LISTENING.txt` مقایسه کنید؛ وکال، ساز، آکورد و ضربه‌های مجاز خودتان و چند pitch را جداگانه آزمایش کنید. نتیجهٔ کور باید توسط شنونده ثبت شود. تست FL Studio، PDC، CPU چند instance و automation همچنان جداگانه لازم است. artifact ابزارهای Windows فایل `blind_ab.py` و `pitch_render.exe` را نیز دارد؛ بسته به ساختار پوشهٔ استخراج‌شده مسیرهای command را اصلاح کنید.


### آزمایش انتخاب موتور هنگام آماده‌سازی

`SelectablePitch` یک نمونهٔ مستقل است و به هیچ VST3 متصل نیست. تنها بانک انتخابی پس از prepare باقی می‌ماند؛ تعویض فقط زمانی مجاز است که تمام پردازش و دسترسی‌ها متوقف شده باشند. هنگام prepare بانک جدید پیش از آزادشدن بانک قدیم ساخته می‌شود تا در صورت خطا بانک قدیمی حفظ شود؛ بنابراین در این لحظهٔ موقت حافظهٔ هر دو مصرف می‌شود. این نمونه برای انتخاب زنده یا automation، احیای state پس از prepare، اطلاع‌رسانی latency به میزبان و هم‌ترازی PDC راه‌حل تولیدی ندارد.

`selectable_benchmark` برای دو نرخ، stereo و pitch ثابت آماده‌سازی و زمان callback را روی همین نمونه اندازه می‌گیرد. زمان wall-clock، scheduler و بار سیستم را شامل می‌شود؛ وجود یا نبود deadline miss تضمینی در DAW نیست. نتایج و گیت‌های اتصال در [گزارش فاز ۱](../reports/phase-1-engine-selection.md) هستند.
