# طرح آزمون کیفیت — HALCYON SHIFT

## داده و ثبت نتایج

از وکال تمیز شامل گفتار، vowel، sibilance، breath و ویبره؛ piano/guitar/bass/synth، percussion/pluck، chord، drum loop و stereo music loop؛ و نیز sine، impulse، سکوت، DC و سطوح پایین/نزدیک full scale استفاده شود. مجوز هر فایل برای توسعه و انتشار دمو جداگانه ثبت شود. هر نتیجه با build، OS/CPU، host، نرخ نمونه، block size، نوع ورودی، پارامتر، latency، روش اندازه‌گیری و فایل مرجع ثبت شود.

## DSP و قراردادها

- **Pitch:** روی sine پایدار و منابع نماینده در ±1، ±3، ±7، ±12 st و انتهای ترکیبی ±13 st، و چند fine؛ پس از warm-up و حذف بخش‌های گذرا، فرکانس هدف `f × 2^((pitch + fine/100)/12)` و خطا `1200 × log2(f_measured/f_target)` محاسبه شود. drift و modulation ناخواسته نیز سنجیده شوند.
- **Mix:** با Input=Output=0 dB و Mix=0، خروجی پس از latency گزارش‌شده با ورودی null-test شود؛ همچنین trimهای غیرصفر طبق مسیر مشخص‌شده تست شوند. Mix=100 فقط wet است؛ در مقادیر میانی و automation جهش یا کلیک نباشد. تفاوت فاز wet/dry در مقادیر میانی ثبت شود.
- **Character:** در 0، پیش‌فرض و 100 با pitch ثابت و loudness-match مقایسه شود؛ صفر با همان مسیر بدون مرحلهٔ Character مقایسه شود، نه لزوماً با ورودی خام. تغییر level و pitch ناخواسته، clipping و artifacts آزموده شوند.
- **Bypass:** On ورودی خامِ تأخیر‌داده‌شده، بدون trim یا wet/Character است؛ Off پردازش فعال است. هر دو مسیر host و UI، تغییر حین playback، و انتقال بدون کلیک بررسی شوند.
- در صورت عرضهٔ Formant، Mode یا Stereo Link، تفاوت واقعی، وضوح وکال، transient، phase correlation، mono compatibility و center stability بررسی شود. این موارد بدون پیاده‌سازی قابل قبول اعلام نمی‌شوند.

## پایداری، عملکرد و host

44.1/48/88.2/96 kHz، mono/stereo، بلوک‌های کوچک/بزرگ/متغیر و صفر در صورت دریافت؛ prepare/reset، stop/start، load/unload و تغییر نرخ در FL Studio. automation سریع و کند تمام پارامترها، ورود عددی، reset و هماهنگی UI؛ project save/reopen و بازیابی preset در صورت عرضه؛ latency گزارش‌شده در برابر تأخیر اندازه‌گیری‌شده و delay compensation؛ silence، denormal، NaN/Inf و peak stress؛ نصب و scan VST3، High-DPI و خوانایی بررسی شوند. CPU در حالت‌ها و بافرهای مختلف، همراه مشخصات سخت‌افزار و روش اندازه‌گیری ثبت شود.

## اهداف عددی اولیه برای آزمایش، نه تضمین انتشار

- در آزمون sine پایدار و پس از warm-up، هدف اکتشافی خطای pitch حداکثر **5 cent** است؛ فرکانس و طول نمونه باید برای تفکیک کافی انتخاب شود.
- در null-test خشک و bypass، هدف اختلاف حداکثر **−90 dBFS peak** پس از جبران دقیق latency، با فرمت floating-point و بدون automation است؛ ابتدا transient اولیهٔ buffer کنار گذاشته شود.
- بودجهٔ CPU و latency هنوز تعیین نشده است: اندازه‌گیری، سخت‌افزار مبنا و سناریوی کاربرد باید در مرحلهٔ prototype پیشنهاد شوند و پیش از release تأیید شوند. اهداف بالا نیز تا ثبت نتایج و تأیید محصول، معیار قراردادی نهایی نیستند.

## گیت پذیرش

تست‌های خودکار قراردادهای بالا بدون خطای شناخته‌شدهٔ بحرانی، عدم crash در آزمون میزبان، automation/state/bypass درست، و latency/CPU مستند و تأییدشده لازم‌اند. در listening test هم‌بلندی و ترجیحاً blind با چند شنونده، pitch-only، pitch+Character و جایگزین موتور با فایل‌های یکسان مقایسه شوند. نتیجهٔ وکال و ساز نماینده نباید در تغییرهای معمول به‌طور آشکار رباتیک یا ناپایدار باشد؛ محدودیت‌های شنیده‌شده ثبت شوند. آستانه‌های قطعی pitch، منابع، بودجهٔ CPU/latency و روش ارزیابی نهایی پیش از release باید تصویب شوند.
