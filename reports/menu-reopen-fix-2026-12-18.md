# رفع باگ باز نشدن دوبارهٔ منو — ۲۰۲۶-۱۲-۱۸

## نشانه

منوی Transient Mode فقط بار اول باز می‌شد؛ پس از بستن، کلیک‌های بعدی هیچ کاری نمی‌کردند. منوی LOAD (که مستقیماً از دکمه باز می‌شود) این مشکل را نداشت.

## علت

JUCE مسیر کلیک ComboBox را از `showPopupIfNotActive()` می‌برد:

```cpp
if (! menuActive) { menuActive = true; MessageManager::callAsync([...] { showPopup(); }); }
```

`ThemedComboBox` تابع `showPopup()` را override می‌کند و منوی تم‌دار را باز می‌کند، اما پرچم داخلی `menuActive` را که JUCE **قبل از** فراخوانی async ست کرده بود پاک نمی‌کرد. بنابراین پس از اولین باز شدن، هر کلیک بعدی `menuActive == true` می‌دید و بی‌صدا برمی‌گشت. عیب در خود منو نبود؛ در نقطهٔ اتصال به ComboBox بود.

## اصلاح

در ابتدای `ThemedComboBox::showPopup()` تابع `hidePopup()` صدا زده می‌شود تا پرچم پاک شود (و فلش ComboBox دوباره رسم شود)، سپس منوی تم‌دار باز می‌شود:

```cpp
void showPopup() override {
    hidePopup();
    if (onShowPopup) onShowPopup();
    else juce::ComboBox::showPopup();
}
```

## آزمون

یک probe محلی با مسیر واقعی کلیک (`ComboBox::mouseDown` با `MouseEvent` ساختگی) و سه چرخهٔ باز/بسته:

| حالت | باز اول | باز دوم | باز سوم |
|---|---|---|---|
| بدون اصلاح | ۱ | **۰** | **۰** |
| با اصلاح | ۱ | ۱ | ۱ |

- `plugin_tests` موفق (snapshot ادیتور، state، reset، stress و مسیر صوتی).
- build ویندوز در CI همان commit.
- فراخوانی مستقیم `showPopup()` این باگ را نشان نمی‌داد چون `showPopupIfNotActive()` را دور می‌زد؛ آزمون باید از مسیر کلیک استفاده کند.
