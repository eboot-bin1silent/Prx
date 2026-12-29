# GTAV_InGame_Msg — GoldHEN PRX لـ GTA V (PS4)

هذا المشروع يبني ملف إضافة **GoldHEN PRX** حقيقياً (`gta5_msg.prx`) يقوم بإظهار رسالة عادية داخل لعبة **Grand Theft Auto V** عبر دوال اللعبة الأصلية (**RAGE HUD Natives**)، **وليس** إشعار نظام PS4 (`sceKernelSendNotificationRequest`) ولا قائمة Mod Menu.

## لماذا لا يمكن بناء ملف .prx بدون OpenOrbis؟
ملف `.prx` في جهاز PS4 هو ملف **FreeBSD 12 ELF** بصيغة **FSELF** موقّعة بمفتاح تطبيق (`--paid 0x3800000000000011`) ومربوطة بـ `crtprx.o` ومكتبات النظام `libSceLibcInternal` و `libkernel` و `libGoldHEN_Hook.a`.

## طريقة البناء (خياران)
### الخيار 1: تلقائياً عبر GitHub Actions (بدون تثبيت أي أدوات)
1. ارفع هذا المجلد إلى مستودع GitHub خاص بك.
2. انتقل إلى تبويب **Actions** وشغّل **Build PS4 GoldHEN PRX**.
3. حمّل ملف `gta5_msg.prx` الجاهز من خانة **Artifacts**.

### الخيار 2: محلياً على Linux / WSL
```bash
export OO_PS4_TOOLCHAIN=/path/to/OpenOrbis-PS4-Toolchain
export GOLDHEN_SDK=/path/to/GoldHEN_Plugins_SDK
chmod +x build.sh
./build.sh
```

## طريقة التثبيت على PS4
1. فعّل **Plugin Loader** من إعدادات **GoldHEN** (الإصدار 2.3 فأحدث).
2. انقل `gta5_msg.prx` عبر FTP إلى:
   `/data/GoldHEN/plugins/gta5_msg.prx`
3. عدّل ملف `/data/GoldHEN/plugins.ini` وأضف قسم اللعبة فقط:
   ```ini
   [CUSA00411]
   /data/GoldHEN/plugins/gta5_msg.prx
   ```
4. شغّل GTA V وستظهر الرسالة داخل شاشة اللعبة نفسها!

> **ملاحظة تقنية مهمة حول التحديث 1.57:**
> تم ضبط بصمة الـ Hook وجدول `scrCommandHashTable` (`0x3E0F910`) على نسخة **CUSA00411 v1.57**.
> تأكد من مطابقة هاشات دوال النص في `src/gta5_natives.hpp` مع Crossmap الخاص بتحديث لعبتك (إذا استخدمت هاشات `b323` مباشرة على `1.57` فلن يجدها `find_native` ما لم تُحوّل إلى هاش `1.57`).
