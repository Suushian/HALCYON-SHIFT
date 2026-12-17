# بررسی اولیهٔ موتورهای Pitch — 2026-12-08

## وضعیت

مقایسهٔ اکتشافی، **نه انتخاب موتور، نتیجهٔ شنیداری، ارزیابی Formant، آزمون host یا معیار انتشار**. موتورهای استفاده‌شده فقط در ابزار مستقل توسعه‌اند و به VST3 فعلی متصل نشده‌اند:

- Signalsmith Stretch 1.4.0، commit `a670068d9aeb64913331d5cc29337b19a457a7df`؛ Signalsmith Linear 0.6.6، commit `7bb1c8f36794d6980080ce817c91f8da8fe56a66`؛ کتابخانه‌ها MIT هستند. preset Default با split computation روشن.
- Rubber Band 4.0.0، commit `1d95888bec3ae0a17c0c4af791810d5a63f6bc35`؛ GPL-2.0-or-later یا تجاری طبق upstream. LiveShifter با `OptionChannelsTogether`، بدون Formant preservation؛ single-file build با FFT/resampler داخلی. گزینهٔ Formant وجود دارد ولی هنوز آزموده نشده است.

پیش از توزیع، سازگاری مجوزها و همهٔ وابستگی‌ها بررسی شود. شرایط استفادهٔ شخصی جایگزین بررسی مجوز نیست.

## روش

[داده‌های خام CSV](pitch-probe-linux-2026-12-08.csv) برای Linux x86_64، CPU گزارش‌شده `Intel Xeon Processor @ 2.60GHz`، GCC 12.2.0 و Release build، روی محیط مجازی مشترک هستند. ورودی چهار ثانیه sine برابر 220 Hz و amplitude 0.2 در دو کانال یکسان؛ 44.1، 48، 88.2 و 96 kHz؛ تغییرهای −13، −12، −7، −3، −1، 0، +1، +3، +7، +12، +13 و +3.37 st. پس از warm-up فرکانس پیک نزدیک هدف در آخرین ثانیه با projection پنجره‌دار و interpolation تخمین زده شده است. این تخمین برای sine ساخته شده و روی صداهای پیچیده معتبر نیست؛ انتخاب پیک یا sideband می‌تواند نتیجه را تحت تأثیر بگذارد. طول 4 ثانیه شامل گرد کردن به block است.

Latencyها مقادیر **گزارش‌شده توسط کتابخانه** هستند، نه اندازه‌گیری impulse و نه latency یک پلاگین با adapter و جبران host. برای Signalsmith جمع input/output latency، و برای Rubber Band مقدار getStartDelay پس از تنظیم ratio گزارش شده است. بلوک‌ها یکسان نیستند: Signalsmith 256 و Rubber Band مقدار ثابت API یعنی 512 نمونه. `realtime_factor` نسبت مجموع زمان دیواری فراخوانی پردازش به طول صوت و `max_block_ms` بیشترین زمان یک فراخوانی مشاهده‌شده است؛ نه CPU درصدی DAW، نه تضمین worst-case، و تحت تأثیر زمان‌بندی محیط مشترک. فقط یک بار اجرا شده است.

## چند مشاهده

در 48 kHz و −3 st، خطای تخمین پیک Signalsmith حدود +10.82 cent و Rubber Band حدود −0.00005 cent بود. در +3 st به‌ترتیب +1.48 و +0.0105 cent بود. در 48 مورد بررسی، 24 تخمین Signalsmith و هیچ تخمین Rubber Band از هدف اولیهٔ 5 cent عبور نکردند؛ بیشترین قدر مطلق تخمین‌ها به‌ترتیب 16.25 و 0.026 cent بود. این نتیجه نیازمند بررسی طیفی/شنیداری و تکرار است و به‌تنهایی برای رتبه‌بندی کیفیت کافی نیست.

مثلاً در 48 kHz و +3 st، latency گزارش‌شده Signalsmith برابر 7200 نمونه (150 ms) و Rubber Band برابر 2288 نمونه (حدود 47.7 ms) است؛ Rubber Band با pitch تغییر latency گزارش می‌کند. برای plugin باید buffer بلوک ثابت، تأخیر adapter، تغییر pitch، گزارش latency ثابت/پویا به host و جبران dry/bypass طراحی و اندازه‌گیری شوند. تفاوت تنظیمات و کیفیت شنیداری هنوز مشخص نیست.

## کار بعدی

رندرهای همسان روی وکال، ساز، drum و stereo مجاز؛ A/B هم‌بلندی و blind؛ آزمون روشن/خاموش Formant، transient، stereo correlation، automation و block-sizeهای DAW؛ تکرار benchmark روی Windows و محاسبهٔ latency واقعی. قبل از اتصال موتور به محصول و انتخاب نهایی، موارد فوق و مجوزها بررسی شوند. CTest اکتشافی فقط sanity check با آستانهٔ 50 cent است و هدف 5 cent را تأیید نمی‌کند.
