# إسراء باص: هيكل المشروع ومفاهيم C++

هاد الملف بيشرح كيف مبني الـ Back end، ووين مستخدم كل مفهوم من مفاهيم C++. ارجع إله قبل المناقشة.

## 1) الطبقات (Layers)

```
 المتصفح (HTML/CSS/JS)                 ← public/
        │  HTTP + JSON
 ┌──────▼──────────────────────────────┐
 │ server/   ApiServer                 │  يستقبل الطلبات، يتحقق من الصلاحيات، يحول الأخطاء لـ HTTP
 ├─────────────────────────────────────┤
 │ services/ TransportService          │  منطق العمل: الطلب، إرسال الباص، الرحلات
 │           DispatchAdvisor           │  خوارزمية اقتراح الباص المناسب
 │           ReportService             │  الإحصائيات وتصدير Excel
 │           AuthService               │  تسجيل الدخول والجلسات
 ├─────────────────────────────────────┤
 │ storage/  Database                  │  البيانات في الذاكرة + حفظها في data.json
 ├─────────────────────────────────────┤
 │ models/   Area, Bus, Trip, User...  │  الكلاسات الأساسية (Entities)
 ├─────────────────────────────────────┤
 │ core/     Repository<T>, Logger,    │  أدوات عامة
 │           Errors, RateLimiter,      │
 │           Scheduler, TimeUtils      │
 └─────────────────────────────────────┘
 cli/ConsoleMenu: قائمة نصية بشاشة السيرفر
```

كل طبقة بتعتمد بس على الطبقة اللي تحتها. مثلاً الـ models ما بتعرف شي عن HTTP، فبنقدر نفحصها بالـ Unit Tests بدون سيرفر.

## 2) خريطة مفاهيم C++ بالمشروع

| المفهوم | وين موجود | شو بيعمل |
|---|---|---|
| **Classes و Encapsulation** | `models/Area.h` و `Bus.h` و `Trip.h` | كل البيانات `private`، والتعديل بيصير بس عن طريق setters بتتحقق من القيم وبترمي `ValidationError` |
| **الوراثة (Inheritance)** | `models/User.h` | `Admin` و `Driver` بيورثوا من `User` |
| **Abstract class و pure virtual** | `User::role()` و `User::can()` | ما بنقدر ننشئ `User` مباشرة، لازم يكون Admin أو Driver |
| **Polymorphism** | `AuthService::require` بتستدعي `user.can(permission)` | نفس الاستدعاء، وكل نوع بيرد حسب صلاحياته |
| **Override واستدعاء نسخة الأب** | `Driver::toJson()` بتستدعي `User::toJson()` وبتضيف رقم الهاتف | |
| **`final`** | `class Admin final` | ما بنقدر نورّث منه |
| **Factory Method** | `User::fromJson` | بيرجع `unique_ptr<User>` من النوع الصح حسب الحقل `role` |
| **`dynamic_cast`** | `Database::findDriver` و `ApiServer.cpp` | بيتأكد إن المستخدم سائق فعلاً (بيرجع `nullptr` إذا مش سائق) |
| **Exceptions مخصصة** | `core/Errors.h` | شجرة أخطاء من `std::runtime_error`، وكل خطأ بيعرف رقم HTTP تبعه (virtual) |
| **Class Template** | `core/Repository.h` | `Repository<T>` واحد بيخدم الخطوط والباصات والرحلات والمستخدمين |
| **Function template overloading** | `entityId(const T&)` و `entityId(const unique_ptr<T>&)` | نفس الكود بيشتغل مع القيم ومع المؤشرات |
| **Variadic templates + fold expression** | `Logger::info(Args&&...)` | `(os << ... << a)` بيجمع أي عدد من القيم برسالة وحدة |
| **Singleton** | `Logger::instance()` | نسخة وحدة بكل البرنامج، والـ copy ممنوع (`= delete`) |
| **State Machine + `enum class`** | `models/Trip.h` | الرحلة بتمشي: Assigned ← EnRoute ← Waiting ← Departed ← Completed، وأي انتقال غلط بيرمي `ConflictError` |
| **Smart pointers** | `unique_ptr<User>` و `unique_ptr<Impl>` | ما في `new` و `delete` يدوي |
| **RAII** | `Scheduler` (destructor بيوقف الـ thread)، `lock_guard`، `shared_lock` | الموارد بتتحرر تلقائياً حتى لو صار exception |
| **Multithreading** | `core/Scheduler.cpp` | thread بالخلفية كل ثانية بيطلّق الباص لما يخلص عداد الانتظار |
| **`condition_variable`** | `Scheduler::loop` | بينام بين الدورات، وبيصحى فوراً عند الإيقاف |
| **`shared_mutex` (قراء/كتّاب)** | `Database::readLock()` و `writeLock()` | أكثر من طالب بيقرأ بنفس الوقت، والتعديل بيصير لحاله |
| **`std::atomic`** | `main.cpp` (`listenFailed`) | متغير بين threadين بدون mutex |
| **STL containers** | `vector`، `deque` (سجل العمليات والـ RateLimiter)، `unordered_map` (الجلسات)، `map`، `set`، `optional` (موقع GPS) | |
| **`priority_queue`** | `DispatchAdvisor::suggest` | الخطوط الأكثر استعجالاً بتطلع أول |
| **Operator overloading** | `Demand::operator<` | ترتيب العناصر داخل الـ priority_queue |
| **Lambdas و STL algorithms** | `find_if`، `remove_if`، `count_if`، `stable_sort`، `max_element`، `any_of` | بكل الـ services |
| **C++17** | structured bindings (`auto [from, to]`)، `std::optional`، `std::filesystem` | |
| **PIMPL** | `server/ApiServer.h` | مكتبة httplib مخفية عن باقي المشروع، فبيصير الـ build أسرع |
| **Dependency Injection** | `main.cpp` | كل service بتاخد اللي بتحتاجه بالـ constructor (by reference) |
| **File I/O** | `Database::save/load` (JSON)، `Logger` (log)، `ReportService::exportCsv` | الحفظ آمن: بنكتب ملف مؤقت وبعدين rename |
| **const-correctness و noexcept** | كل الـ getters | |
| **Hashing** | `core/Sha256.h` | كلمات المرور مخزنة كـ SHA-256 مع salt عشوائي، مش نص عادي |

## 3) المخططات (UML)

- **Class Diagram:** `docs/class-diagram.png` (والمصدر `class-diagram.mmd`)
- **شجرة الأخطاء:** `docs/errors-diagram.png`
- **حالات الرحلة (State Diagram):** `docs/trip-states.png`

![Class diagram](class-diagram.png)
![Trip states](trip-states.png)

## 4) مسار طلب «أحتاج باص» خطوة بخطوة

1. الطالب بيضغط الزر، والمتصفح بيبعت `POST /api/student/request {device, areaId}`.
2. `ApiServer` بياخد **write lock** وبيستدعي `TransportService::requestBus`.
3. `RateLimiter::allow(ip)` بيتأكد إن الشبكة ما بعتت طلبات كثيرة.
4. إذا في باص جاي على نفس الخط وفيه مقعد فاضي، الطالب بينضاف عليه فوراً (`Trip::addRider`). غير هيك بينضاف لقائمة الانتظار `pending`.
5. `Database::save()` بيكتب `data.json`، وبعدين بينفك القفل.
6. لوحة مسؤول الحركة بتسأل كل 4 ثواني، و`DispatchAdvisor` بيرتب الخطوط وبيقترح الباص.
7. لما السائق يضغط «وصلت»، الحالة بتصير `Waiting`. و`Scheduler` (thread ثاني) بيستدعي `tick()` كل ثانية، وأول ما يخلص العداد الحالة بتصير `Departed` لحالها.

## 5) الفحص (Unit Tests)

ملف `backend/tests/test_main.cpp` فيه **17 حالة فحص (113 assertion)** باستخدام مكتبة doctest. بتفحص:
- الوقت وتحويل المواعيد (01:00 = الواحدة ظهراً)
- التحقق من البيانات بالـ setters
- الوراثة والصلاحيات والـ Factory
- `Repository<T>` مع القيم ومع `unique_ptr`
- حالات الرحلة والانتقالات الممنوعة
- الـ RateLimiter
- مسار كامل: طلب، إرسال، انطلاق، وصول، انطلاق تلقائي، إنهاء
- خوارزمية الاقتراح والتقارير والـ CSV
- الحفظ والتحميل، وتحديث ملف بيانات قديم

التشغيل: `build-linux.sh test` أو `ctest` بعد البناء بـ CMake.
