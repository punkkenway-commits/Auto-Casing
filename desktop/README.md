# Well Data Manager — Desktop (Windows)

The desktop edition of `Well_Data_Manager.html`: the same program, installed on the computer, with its data kept as files in a folder you can see, back up and move.

## بالعربي

### التنصيب
1. شغّل `WellDataManager-Setup-2.1.0.exe`.
2. إذا ظهرت رسالة Windows SmartScreen («Windows protected your PC») اضغط **More info** ثم **Run anyway** — تظهر لأن البرنامج غير موقّع رقمياً بشهادة تجارية.
3. اختر «لي فقط» (لا يحتاج صلاحيات مدير) أو «لكل المستخدمين»، ثم المجلد، ثم Install.
4. يُنشأ اختصار على سطح المكتب وفي قائمة Start.

يعمل على Windows 10 و 11 (64-bit)، وبدون إنترنت.

### الواجهة (الإصدار 2.1)
- **Well Explorer** على اليسار: الشركات ← الحقول ← الآبار، وتحت كل بئر البطانات (Casing) مرتبة من الأكبر للأصغر. اضغط على بطانة لتفتح جدول البطانات، وبالزر الأيمن تعدّلها أو تحذفها.
- **ملخص** أسفل الشجرة للبئر أو الحقل أو الشركة المفتوحة (يُطوى بالضغط على عنوانه).
- **شريط أدوات** بأزرار ونصوص: جديد، استيراد، تصدير، نسخة احتياطية، بئر جديدة، والصفحات الرئيسية، والتقرير. عندما تضيق النافذة تختفي النصوص وتبقى الأيقونات.
- الجداول بخط أرقام ثابت العرض والوحدة تحت اسم العمود.
- السمة الفاتحة هي الافتراضية، والداكنة متاحة من زر السمة أو من الإعدادات.

### أين تُحفظ البيانات؟
في المجلد: `المستندات\Well Data Manager` (يمكن تغييره من الإعدادات ← البيانات والنسخ الاحتياطي).

| الملف / المجلد | المحتوى |
|---|---|
| `database.json` | قاعدة البيانات (الشركات، الحقول، الآبار، البطانات، NPT، المشاكل) |
| `database.journal` | آخر التغييرات — كل حفظ يُكتب على القرص فوراً ثم يُدمج تلقائياً |
| `attachments\` | الصور والملفات المرفوعة |
| `backups\` | نسخة احتياطية تلقائية كل يوم (يُحتفظ بآخر 30 نسخة) |

- **نسخ احتياطي إلى مجلد / فلاشة:** ملف ← نسخة احتياطية ← نسخ إلى مجلد (يتضمن كل الصور والملفات).
- **الاسترجاع:** ملف ← استرجاع ← من مجلد نسخة احتياطية / من ملف JSON / من نسخة تلقائية. قبل أي استرجاع يُعمل نسخة أمان من البيانات الحالية.
- **المحذوفات:** الحذف ينقل السجل (مع كل ما تحته) إلى «المحذوفات»، ويمكن التراجع أو الاسترجاع لاحقاً.
- **إذا تضرر ملف القاعدة** (انقطاع كهرباء مثلاً) يسترجع البرنامج تلقائياً آخر نسخة سليمة ويُبقي الملف المتضرر جانباً.
- **إلغاء التنصيب لا يحذف البيانات.**
- لا تفتح نفس مجلد البيانات من حاسبتين بنفس الوقت (البرنامج ينبّه إذا حصل ذلك).

### نقل البيانات من نسخة المتصفح (HTML)
1. في نسخة المتصفح: الإعدادات ← البيانات والنسخ الاحتياطي ← تصدير نسخة احتياطية كاملة (JSON).
2. في البرنامج المنصّب: ملف ← استرجاع ← من ملف نسخة احتياطية (JSON) ← دمج أو استبدال.

## Building

Requirements: Node.js 20 or newer. The installer can be built on Windows, macOS or Linux.

```bash
cd desktop
npm install
npm start          # run the app from source
npm run dist       # build dist/WellDataManager-Setup-<version>.exe
```

- The user interface is the single file `../Well_Data_Manager.html`. `scripts/sync.js` copies it to `renderer/index.html` before `start` and `dist`, so edit the HTML file, not the copy.
- `npm run icons` redraws `build/icon.ico`, `assets/icon.png` and the installer images from code (`scripts/make-icons.js`).
- `WDM_DATA_DIR=<folder>` opens a different data folder (useful for testing).
- F12 opens the developer tools.

| File | Role |
|---|---|
| `main.js` | Window, dialogs, PDF export, IPC handlers |
| `preload.js` | The `window.wdmDesktop` bridge the page uses (context-isolated, sandboxed) |
| `store.js` | File database: snapshot + fsync'd journal, attachments, daily backups, recovery, folder lock |
| `scripts/` | `sync.js` (copy the HTML), `make-icons.js` (icons and installer images) |
