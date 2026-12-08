# Stereo Link — نسخهٔ آزمایشی

## رفتار

کنترل `Stereo Link` به‌صورت پارامتر Boolean با پیش‌فرض روشن به UI و automation افزوده شده است. روشن از گزینهٔ کانال‌های مرتبط Rubber Band (mid/side) و خاموش از گزینهٔ کانال‌های جداگانهٔ آن (L/R) استفاده می‌کند. در mono هر دو انتخاب مسیر یکسان دارند. این کنترل با Stereo Width متفاوت است: Link ساختار پردازش pitch را انتخاب می‌کند، Width پس از آن پهنای wet را تنظیم می‌کند. dry و bypass تحت تأثیر Link قرار نمی‌گیرند.

برای جلوگیری از ساخت موتور و دورهٔ warm-up در callback، هر دو مسیر در stereo همواره پردازش می‌شوند؛ خروجی‌ها به بودجهٔ تأخیر مشترک هم‌تراز و در طول ۳۰ ms crossfade می‌شوند. این انتقال تضمین phase یکسان، نبود افت سطح یا نبود کلیک در تمام موارد نیست. در mono تنها یک موتور فعال است. schema 4 این پارامتر را ذخیره می‌کند؛ state/presetهای schema 1 تا 3 به Link روشن مهاجرت می‌کنند.

## کارایی و محدودیت

اجرای موازی دو موتور مصرف را نسبت به موتور منفرد افزایش می‌دهد. [سنجش اکتشافی](variant-bank-research.md) در VM و Windows runner در برخی شرایط 96 kHz/128 از مهلت callback عبور را مشاهده کرد؛ نتایج تضمین وضعیت سیستم کاربر نیستند اما این ریسک را جدی نگه می‌دارند. کارایی چند instance، تغییر هم‌زمان pitch/link، phase، mono compatibility و listening test در FL Studio باید جداگانه بررسی شوند. این قابلیت release-ready اعلام نمی‌شود.

آزمون مستقل مقایسهٔ خروجی دو حالت، automation، reset، شمارش محدود تخصیص و پیک impulse در unity را بررسی می‌کند. تست processor برای migration، پارامتر و تفاوت خروجی اضافه شده و [Windows CI](https://github.com/Suushian/HALCYON-SHIFT/actions/runs/48148284961) برای commit `a9a8860` در دو job موفق شد. آزمون واقعی FL Studio همچنان باز است. آزمون مستقل تکمیلی automation با تقسیم‌بندی‌های متفاوت block نیز در Linux Release و ASan/UBSan موفق بود؛ این آزمون جایگزین شنیدن انتقال نیست.
