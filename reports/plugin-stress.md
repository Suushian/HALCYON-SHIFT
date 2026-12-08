# آزمون پایداری خودکار مسیر پلاگین

## محدوده

`plugin_stress` روی processor واقعی، در 44.1/48/88.2/96 kHz و mono/stereo، بلوک‌های 1 تا 2048 نمونه (بزرگ‌تر از اندازهٔ prepare هم)، بلوک صفر، تغییرات متوالی Pitch/Fine/Mix/Character/Formant/Stereo/Bypass و مسیر host bypass اجرا می‌شود. ورودی NaN، Inf و denormal تزریق شده و خروجی باید finite باشد؛ بعد از reprepare نیز مسیر dry در سکوت باید ساکت بماند. آزمون فقط `operator new` همان thread را داخل callback شمارش می‌کند؛ عدم مشاهدهٔ آن اثبات نبود `malloc`، قفل یا تخصیص در همهٔ مسیرها نیست.

آزمون زمان دیواری مجموع callbackها نسبت به طول صوت و بیشترین زمان مشاهده‌شدهٔ یک بلوک را چاپ می‌کند؛ این مقادیر تنها برای تشخیص اولیه‌اند و CPU درصدی DAW، پروفایل سخت‌افزار کاربر یا تضمین deadline نیستند. نتیجهٔ آزمون برای هر commit باید در Windows CI همان commit بررسی شود. در Linux محیط توسعه فقط آزمون‌های مستقل DSP قابل اجرا هستند، نه تست JUCE/میزبان.

این آزمون جایگزین تست دستی automation، پروژه، تغییر نرخ، latency compensation و شنیدن در FL Studio نیست. تست کیفیت Mode، stereo linking انتخابی و preset browser پیشرفته هنوز موضوع فازهای آینده‌اند.
