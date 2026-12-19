# إسراء باص — Israa Bus (الإصدار 3)

> نظام ذكي لإدارة مواصلات جامعة الإسراء. بيربط الطلب الفعلي للطلاب بالجدول الثابت، فبيقلل انتظار الطلاب والرحلات الفاضية.

| الواجهة | الرابط | تسجيل دخول؟ |
|---|---|---|
| الطالب (الرئيسية) | `http://IP:8080/` | لا، زر واحد بس «أحتاج باص» |
| السائق | `http://IP:8080/driver.html` | نعم |
| مسؤول الحركة | `http://IP:8080/admin.html` | نعم |

الـ Back end مكتوب بـ **C++17** ومقسّم لكلاسات (OOP). الواجهات HTML/CSS/JavaScript بألوان قريبة من موقع الجامعة.

📄 **للمناقشة:**
- `docs/Israa-Bus-Documentation.pdf`: توثيق المشروع الكامل (29 صفحة)، ومصدره القابل للتعديل `docs/report/report.html`.
- `docs/ARCHITECTURE.md`: هيكل المشروع، ووين مستخدم كل مفهوم C++ بالملف والسطر.
- `docs/DEFENSE.md`: أسئلة متوقعة وأجوبتها، وترتيب العرض.
- `docs/*.png`: مخططات UML.

## طريقة العمل

1. **الطالب** بيختار خطه وبيضغط **«أحتاج باص»**.
2. الطلب بيظهر عند **مسؤول الحركة**. **الاقتراح الذكي** بيرتب الخطوط حسب الأولوية وبيقترح أنسب باص، والمسؤول بيضغط «تنفيذ».
3. **السائق** بيضغط **«انطلقت»**. الطالب بيشوف *«بحتاج ربع ساعة للوصول»* مع عداد، وبيشوف **موقع الباص على الخريطة** (GPS).
4. السائق بيضغط **«وصلت»**، فبيبدأ **عداد انتظار تلقائي 10 دقائق**.
5. لما يخلص العداد، **الباص بينطلق لحاله** (Thread بالخلفية)، وبعدين السائق بيضغط «تم إيصال الطلاب».

## الجديد بالإصدار 3

**الكود (C++):**
- تقسيم لكلاسات وطبقات: models، services، storage، server، core، cli.
- وراثة و Polymorphism: `User` ← `Admin` و `Driver`.
- Exceptions مخصصة، و Template `Repository<T>`، و State Machine للرحلة.
- Multithreading: `Scheduler` و `shared_mutex` و `condition_variable`.
- حماية من الضغط المتكرر: `RateLimiter`.
- ملف سجل `logs/israa_bus.log` (Singleton Logger).
- قائمة تحكم نصية بشاشة السيرفر (Console Menu).
- **17 Unit Test** (113 فحص).

**الميزات:**
- 💡 **اقتراح ذكي** لإرسال الباصات (priority queue + best fit).
- 🗺️ **تتبع الباص بالـ GPS** على خريطة، للطالب ولمسؤول الحركة.
- 📊 **تقارير**: عدد الطلبات والطلاب، متوسط الانتظار والوصول، ساعة الذروة، أكثر الخطوط طلباً. وكمان **تصدير Excel (CSV)**.
- 📝 **سجل العمليات**: مين عمل شو ومتى.
- 📱 **PWA**: الموقع بينضاف على شاشة الجوال كتطبيق.

## الخطوط والمواعيد

النظام فيه **47 خط** جاهز من «جدول حركة الباصات ومواعيد الجولات للعام الدراسي 2026 - 2027»، ولكل خط محطاته ومواعيد انطلاقه.
المواعيد من 6:00 لـ 11:59 صباحاً، ومن 12:00 لـ 5:59 مساءً (مثلاً 01:00 = الواحدة ظهراً).
القائمة الأصلية موجودة بملف `backend/include/ib/data/DefaultLines.h`، وبتقدر تعدلها من لوحة مسؤول الحركة.

## التشغيل على Windows

اضغط دبل كليك على **`start-windows.bat`**، وبعدين افتح `http://localhost:8080` بـ Chrome.

- **من جوالات الطلاب على نفس الشبكة:** افتح `http://IP-الجهاز:8080`. إذا طلب Windows Firewall إذن، اختار Allow.
- **قائمة التحكم:** بشاشة السيرفر السوداء بتظهر قائمة (ملخص، الطلاب المنتظرين، الرحلات، الباصات، سجل العمليات، تقرير اليوم، حفظ البيانات). الرقم `0` بيوقف السيرفر.
- **الخريطة:** بتحتاج إنترنت عشان تحمّل صور الشوارع.
- **مشاركة موقع السائق (GPS):** المتصفحات بتسمح فيها بس على `localhost` أو HTTPS. للتجربة على جوال من الشبكة المحلية، بـ Chrome على الجوال افتح
  `chrome://flags/#unsafely-treat-insecure-origin-as-secure` وضيف `http://IP-الجهاز:8080`.

### إعادة البناء من الكود

| الطريقة | البرنامج | الفحص |
|---|---|---|
| MinGW (g++) على Windows | `build-windows-mingw.bat` | `run-tests-windows.bat` |
| Visual Studio 2019/2022 | File ← Open ← Folder ← مجلد `backend` ← Build | شغّل `israa_tests` |
| Linux / macOS | `./build-linux.sh` | `./build-linux.sh test` |
| CMake | `cmake -S backend -B build && cmake --build build` | `ctest --test-dir build` |

شغّل البرنامج من مجلد المشروع الرئيسي عشان يلاقي مجلد `public`. خيارات التشغيل:
- `israa_bus 8080`: رقم المنفذ.
- `--no-console`: بدون قائمة التحكم.

## الحسابات الافتراضية (غيّرها!)

| الدور | اسم المستخدم | كلمة المرور |
|---|---|---|
| مسؤول الحركة | `admin` | `admin123` |
| سائق تجريبي (باص 12) | `driver1` | `1234` |
| سائق تجريبي (باص 7) | `driver2` | `1234` |

البيانات بتنحفظ بملف `data.json`. إذا بدك تبدأ من جديد، احذفه. الملفات القديمة من الإصدارات السابقة بتتحدث تلقائياً.

## هيكل المشروع

```
israa-bus/
├── backend/
│   ├── include/ib/            ← ملفات .h
│   │   ├── core/              ← Repository<T>, Errors, Logger, RateLimiter, Scheduler, Sha256, TimeUtils
│   │   ├── models/            ← Area, Bus, Trip, User(Admin/Driver), Records
│   │   ├── services/          ← TransportService, DispatchAdvisor, ReportService, AuthService
│   │   ├── storage/           ← Database
│   │   ├── server/            ← ApiServer
│   │   ├── cli/               ← ConsoleMenu
│   │   └── data/              ← DefaultLines (جدول 2026-2027)
│   ├── src/                   ← ملفات .cpp و main.cpp
│   ├── tests/test_main.cpp    ← Unit Tests
│   ├── third_party/           ← cpp-httplib, nlohmann/json, doctest
│   └── CMakeLists.txt
├── public/                    ← الواجهات (الطالب، السائق، المسؤول) + الخرائط (Leaflet)
├── docs/                      ← التوثيق والمخططات
├── brand/                     ← الشعار
├── windows/                   ← israa_bus.exe و israa_tests.exe جاهزين
└── start-windows.bat
```

## واجهة الـ API

| المجموعة | الروابط |
|---|---|
| عامة | `GET /api/health` · `GET /api/areas` · `GET /api/student/status` · `POST /api/student/request` · `POST /api/student/cancel` |
| الدخول | `POST /api/login {username, password, role}` · `POST /api/logout` |
| مسؤول الحركة | `GET /api/admin/overview` · `activity` · `live` · `reports?range=today\|week\|month\|all` · `reports/export.csv` |
| | `POST/PUT/DELETE /api/admin/areas\|buses\|drivers` · `POST /api/admin/dispatch` · `POST /api/admin/trips/{id}/cancel\|finish` · `POST /api/admin/settings\|password` |
| السائق | `GET /api/driver/me` · `POST /api/driver/trips/{id}/start\|arrive\|complete\|location` |

الأخطاء بترجع JSON مثل `{"error": "...", "kind": "ConflictError"}`، مع رقم HTTP المناسب (400 / 401 / 403 / 404 / 409 / 429).

## نشر الموقع برابط على الإنترنت

> ⚠️ قبل ما تنشر الرابط: غيّر كلمة مرور `admin` من «الإعدادات»، وكلمات مرور السائقين.

### الطريقة 1: رابط سريع من جهازك (مجاني، بدون حساب)
دبل كليك على **`share-link-windows.bat`**. أول مرة بينزّل برنامج cloudflared، وبعدين بيطلعلك رابط مثل
`https://xxxx-xxxx.trycloudflare.com`. انسخه وابعته لأي حد.
- الرابط **HTTPS**، فمشاركة موقع السائق (GPS) بتشتغل على الجوالات بدون أي إعدادات.
- الرابط بيشتغل بس وجهازك شغال والنافذتين مفتوحات، وبيتغير كل مرة بتشغله. ممتاز للعرض والمناقشة.

### الطريقة 2: رابط ثابت على سيرفر (Render، مجاني)

[![Deploy to Render](https://render.com/images/deploy-to-render-button.svg)](https://render.com/deploy?repo=https://github.com/aabd83931-web/isra-buss)

1. اضغط الزر فوق، وسجّل دخول على Render بحساب GitHub.
2. اضغط **Deploy Blueprint** (أو Apply)، واستنى كم دقيقة لحد ما يخلص البناء.
3. بيطلعلك رابط ثابت مثل `https://israa-bus.onrender.com`.
4. **كلمة مرور مسؤول الحركة** ما بتكون `admin123` على الرابط العام. Render بيولّد كلمة مرور عشوائية: افتح الخدمة على Render، بعدين **Environment**، وشوف قيمة `ADMIN_PASSWORD`. وبتقدر تغيرها من نفس المكان.

ملاحظات على النسخة المجانية:
- السيرفر بينام إذا ما حد فاته 15 دقيقة، وأول فتحة بعدها بتاخد حوالي دقيقة.
- البيانات (الطلبات والرحلات والتعديلات) بترجع للبداية كل ما السيرفر ينام أو يعيد التشغيل. للحفظ الدائم ضيف Disk (مدفوع) وحط `DATA_DIR=/var/data`.

متغيرات البيئة اللي البرنامج بيقرأها:
- `PORT`: رقم المنفذ.
- `DATA_DIR`: مكان حفظ البيانات.
- `TRUST_PROXY=1`: عشان الحماية من الضغط المتكرر تعرف IP الطالب الحقيقي ورا السيرفر الوسيط.
- `ADMIN_PASSWORD`: كلمة مرور مسؤول الحركة (6 أحرف أو أكثر). بتنطبق كل ما يشتغل السيرفر، والمسافات بأولها وآخرها بتنشال. إذا كانت أقصر من 6، السيرفر بيتجاهلها وبيكتب السبب بالـ Logs. إذا مش محددة، بتكون `admin123`.
