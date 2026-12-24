<div dir="rtl">

# SALTGLASS

[Read this in English](README.md)

لعبة قتال جوي أصلية لمحرك Unreal Engine 5: تسع طلعات، ومفترقان في القصة، وثلاث نهايات، وخمس طائرات، وحظيرة لاختيار الطائرة، ومحادثات راديو، وموسيقى تتبع إيقاع المعركة.

اللعبة من نفس نوع ألعاب القتال الجوي على أجهزة التسعينات، لكنها ليست نسخة من أي واحدة منها. الاسم والعالم والشخصيات والطائرات والمراحل والشكل والموسيقى كلها صُنعت لهذه اللعبة. الأراضي والمجسمات والأصوات والموسيقى يولّدها الكود أثناء اللعب، والملفات المستوردة الوحيدة هي أربعة خطوط برخصة مفتوحة.

## ما الذي تم اختباره

| الجزء | الحالة |
| --- | --- |
| نواة اللعبة <code dir="ltr">Source/Saltglass/Core</code> | نجح 106 فحوص آلية، ونجحت أيضاً مع فحص أخطاء الذاكرة. لاعب آلي يفوز بكل طلعة وبكل فرع من القصة على مستويات الصعوبة الثلاثة. |
| نسخة المتصفح <code dir="ltr">Tools/WebPreview</code> | لُعبت آلياً في Chromium بلوحة المفاتيح والماوس ويد التحكم واللمس. الصوت فُحص كأرقام فقط ولم يستمع إليه أحد بعد. |
| طبقة Unreal <code dir="ltr">Source/Saltglass/Unreal</code> و<code dir="ltr">Content/Python</code> | **لم تُبنَ ولم تُشغَّل داخل Unreal Engine بعد**، لأن المحرك لم يكن متوفراً في المكان الذي كُتبت فيه. تم التحقق من كود C++ مقابل ملفات بديلة عن ملفات المحرك، وكود الـ shaders يُترجم بنجاح بمترجم Microsoft. توقّع بعض التصحيحات البسيطة عند أول بناء. |

## فتح المشروع في Unreal

1. ثبّت Unreal Engine 5.6 وأدوات C++. على Windows هي Visual Studio 2022 مع الخيار <span dir="ltr">"Game development with C++"</span>. الكود مكتوب للإصدار 5.4 وما بعده. لاستعمال إصدار آخر اضغط بالزر الأيمن على <code dir="ltr">Saltglass.uproject</code> واختر **Switch Unreal Engine version**.
2. افتح <code dir="ltr">Saltglass.uproject</code> بنقرتين، واختر **Yes** عندما يعرض المحرر بناء الـ modules الناقصة. إذا فشل البناء، أنشئ ملفات المشروع من نفس قائمة الزر الأيمن ثم ابنِه من Visual Studio حتى ترى رسائل الخطأ.
3. عند أول تشغيل يصنع المحرر المواد (materials) بنفسه داخل <code dir="ltr">Content/Materials</code>. لصنعها يدوياً: **Tools > Execute Python Script** ثم اختر <code dir="ltr">Content/Python/saltglass_materials.py</code>.
4. اضغط **Play**. المرحلة فارغة عن قصد، لأن اللعبة تبني عالمها عند التشغيل.

داخل المحرر زر Escape ينهي اللعب، لذلك استعمل **P** للإيقاف المؤقت هناك.

لعمل نسخة مستقلة افتح المشروع في المحرر مرة واحدة أولاً حتى تُصنع المواد، ثم استعمل **Platforms > Package Project**.

## التحكم

| | لوحة المفاتيح والماوس | يد التحكم |
| --- | --- | --- |
| التوجيه | الماوس أو الأسهم | العصا اليسرى |
| أسرع / أبطأ | W / S | RT / LT |
| انعطاف حاد | W و S معاً | RT و LT معاً |
| الدفة | A / D | LB / RB |
| الرشاش | زر الماوس الأيسر أو Space | A |
| صاروخ Dart | زر الماوس الأيمن أو E | B |
| السلاح الخاص | زر الماوس الأوسط أو Q | X |
| الشعلات الحرارية | R | السهم الأسفل |
| الهدف التالي | Tab | Y |
| النظر إلى الهدف | استمر بضغط F | استمر بضغط السهم الأعلى |
| النظر حولك | | العصا اليمنى |
| تغيير الكاميرا | C | View |
| إيقاف مؤقت | Esc أو P | Menu |

على شاشة اللمس: النصف الأيسر للتوجيه، والأزرار على اليمين للباقي.

## بدون Unreal

**في المتصفح:** افتح الملف <code dir="ltr">Tools/WebPreview/dist/saltglass.html</code>. هو ملف واحد ولا يحتاج إلى خادم. لبنائه من جديد (على Windows اكتب <code>python</code> بدل <code>python3</code> هنا وفي الاختبارات):

<div dir="ltr">

```
python3 -m pip install ziglang
python3 Tools/WebPreview/build.py
```

</div>

**الاختبارات** تحتاج Python مع clang أو gcc، وتنتهي في أقل من دقيقة:

<div dir="ltr">

```
python3 Tools/Tests/run.py
python3 Tools/Tests/run.py --sanitize
```

</div>

## كيف بُنيت

كل القواعد والقوائم وقرارات الرسم والصوت موجودة في نواة C++17 لا تعرف شيئاً عن المحرك. Unreal والمتصفح طبقتان خفيفتان تعطيان النواة المدخلات وترسمان ما تطلبه. لهذا يمكن اختبار نفس اللعبة على أي جهاز.

| لتغيير | انظر في |
| --- | --- |
| الطائرات والأعداء والصعوبة | <code dir="ltr">Core/SgTables.cpp</code> |
| الطلعات ومحادثات الراديو | <code dir="ltr">Core/SgSorties.cpp</code> |
| نصوص المهمات والمقدمة والنهايات | <code dir="ltr">Core/SgStory.cpp</code> |
| الطيران والأسلحة وسلوك الأعداء | <code dir="ltr">Core/SgWorld.cpp</code> |
| أشكال الطائرات والسفن والمباني | <code dir="ltr">Core/SgModels.cpp</code> |
| الأراضي | <code dir="ltr">Core/SgTerrain.cpp</code> و<code dir="ltr">Core/SgScenery.cpp</code> |
| الموسيقى والأصوات | <code dir="ltr">Core/SgAudio.cpp</code> |
| العدادات والقوائم | <code dir="ltr">Core/SgHud.cpp</code> و<code dir="ltr">Core/SgMenus.cpp</code> |
| المواد في Unreal | <code dir="ltr">Content/Python/saltglass_materials.py</code> |
| طريقة عرض اللعبة في Unreal | <code dir="ltr">Unreal/SgDirector.cpp</code> |

المجلدان <code dir="ltr">Core</code> و<code dir="ltr">Unreal</code> موجودان داخل <code dir="ltr">Source/Saltglass</code>.

## حدود معروفة

- الراديو نص فقط، بدون أصوات ممثلين.
- أزرار التحكم ثابتة ولا يمكن تغييرها من داخل اللعبة.
- لم تُقَس السرعة على كرت شاشة حقيقي، لا في Unreal ولا في المتصفح.
- نسخة المتصفح تحفظ التقدم على نفس الجهاز فقط.

## قبل النشر

- الخطوط (B612 و B612 Mono و Alegreya Sans و Marcellus) برخصة SIL Open Font License، ونصوص الرخصة في <code dir="ltr">Content/Fonts</code>.
- رخصة Epic تطلب من الألعاب المصنوعة بـ Unreal Engine عرض إشعار علامتها التجارية. خذ النص الحالي من اتفاقية Epic وأضفه إلى شاشة Credits.
- لم يتحقق أحد من أن اسم SALTGLASS متاح كعلامة تجارية.

</div>
