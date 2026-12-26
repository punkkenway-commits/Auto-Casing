<div dir="rtl">

# SALTGLASS

[Read this in English](README.md)

لعبة قتال جوي أصلية لمحرك Unreal Engine 5: تسع طلعات، ومفترقان في القصة، وثلاث نهايات، وخمس طائرات، وحظيرة لاختيار الطائرة، ومحادثات راديو، وموسيقى تتبع إيقاع المعركة.

اللعبة من نفس نوع ألعاب القتال الجوي على أجهزة التسعينات، لكنها ليست نسخة من أي واحدة منها. الاسم والعالم والشخصيات والمراحل والشكل والموسيقى كلها صُنعت لهذه اللعبة، أما الطائرات فأنواع حقيقية. الأراضي والمجسمات والأصوات والموسيقى يولّدها الكود أثناء اللعب، والملفات المستوردة الوحيدة هي أربعة خطوط برخصة مفتوحة.

## ما الذي تم اختباره

| الجزء | الحالة |
| --- | --- |
| نواة اللعبة <code dir="ltr">Source/Saltglass/Core</code> | نجحت 108 فحوص آلية، ونجحت أيضاً مع فحص أخطاء الذاكرة. لاعب آلي يفوز بكل طلعة وبكل فرع من القصة على مستويات الصعوبة الثلاثة. |
| نسخة المتصفح <code dir="ltr">Tools/WebPreview</code> | لُعبت آلياً في Chromium بلوحة المفاتيح والماوس ويد التحكم واللمس. الصوت فُحص كأرقام فقط ولم يستمع إليه أحد بعد. |
| طبقة Unreal <code dir="ltr">Source/Saltglass/Unreal</code> و<code dir="ltr">Content/Python</code> | **لم تُبنَ ولم تُشغَّل داخل Unreal Engine بعد**، لأن المحرك لم يكن متوفراً في المكان الذي كُتبت فيه. تم التحقق من كود C++ مقابل ملفات بديلة عن ملفات المحرك، وكود الـ shaders يُترجم بنجاح بمترجم Microsoft. توقّع بعض التصحيحات البسيطة عند أول بناء. |

## الطائرات

عشر طائرات حقيقية، مجسماتها يبنيها كود اللعبة نفسه من الأرقام المنشورة. الفحوص الآلية تقارن الطول والعرض والارتفاع بهذه الأرقام وتسمح بفرق 2.5%. (عرض F-16C يشمل أيضاً الصواريخ على طرفي الجناح.)

| الطائرة | من يقودها | الطول والعرض والارتفاع (م) | أسلحتها |
| --- | --- | --- | --- |
| F-16C | أنت وسرب Lantern | 15.03 و9.45 و5.09 | AIM-9X وAIM-120C |
| Eurofighter Typhoon | أنت | 15.96 و10.95 و5.28 | AIM-9L وMeteor |
| F-15E | أنت | 19.43 و13.05 و5.63 | AIM-9X وGBU-31 |
| F-22A | أنت | 18.92 و13.56 و5.08 | AIM-9X وAIM-120D |
| Su-57 | Collector Nine ثم أنت | حوالي 20.1 و14.1 و4.6 | R-73 وR-77M |
| Su-35S | سرب Collector Nine | 21.9 و15.3 و5.9 | R-73 |
| MiG-29 | قوات Authority | 17.32 و11.36 و4.73 | R-73 |
| MiG-31 | قوات Authority | 22.69 و13.46 و6.15 | R-33 |
| Tu-95MS | قوات Authority | 49.13 و50.04 و13.3 | |
| S-70 | قوات Authority | حوالي 14 و20 و3.5 | |

- صانع Su-57 وS-70 لم ينشر أبعاداً رسمية، فأبعادهما تقديرية.
- أسطح التحكم والمراوح تتحرك مع أوامر الطيار، والعجلات تظهر في الحظيرة.
- في القمرة عدادات وشاشة عرض أمامية ومقعد قذف وطيار تحت زجاج شفاف. اضغط C حتى تجلس فيها.
- السرعة والدوران وعدد الصواريخ مختارة للعب، وليست أرقام الطائرات الحقيقية. الشعارات وألوان الأسراب من صنع اللعبة.

## كيف يُصنع العالم

| التقنية | ماذا تفعل هنا | الكود في <code dir="ltr">Core/</code> | في Unreal |
| --- | --- | --- | --- |
| Hydraulic Erosion | المطر يجري على الأرض ويحفر فيها الأخاديد والوديان. الطائرة تصطدم بالأرض المحفورة نفسها، فهي ليست شكلاً فقط. | <code dir="ltr">SgErosion</code> و<code dir="ltr">SgTerrain</code> | نفس الارتفاعات |
| Geometry Clipmaps | الأرض ثماني شبكات متداخلة حول الكاميرا، وعند الحركة تُحسب الأشرطة الجديدة فقط. | <code dir="ltr">SgClipmap</code> | <code dir="ltr">ApplyGround</code> في <code dir="ltr">SgDirector.cpp</code> |
| Texture Splatting | أربع مواد لكل أرض، مثل الرمل والنبات والصخر والثلج. عند التقاء مادتين تظهر الأعلى منهما. | <code dir="ltr">SgTerrain</code> و<code dir="ltr">SgGround</code> | المادة <code dir="ltr">M_SgGround</code> |
| Rayleigh Scattering | لون السماء محسوب من تشتت ضوء الشمس في الهواء، مع الغبار (Mie) والأوزون، ثم يُمزج مع ألوان كل طلعة. | <code dir="ltr">SgAtmosphere</code> | المادة <code dir="ltr">M_SgSky</code> |
| Image Based Lighting | نفس السماء تضيء كل شيء، حسب خشونة كل سطح. | <code dir="ltr">SgAtmosphere</code> | الـ Sky Light في المحرك يلتقط السماء |
| Crepuscular Rays | أشعة ضوء تظهر عندما تقف الغيوم أو الأبراج أو الجبال أمام الشمس. | لا يوجد، تتم أثناء الرسم | الـ Light Shafts في المحرك |
| Wave Function Collapse | يخطط المدن الأربع: شوارع وصفوف بيوت وساحات وأبراج تتركب مع بعضها. | <code dir="ltr">SgWave</code> و<code dir="ltr">SgScenery</code> | نفس المدن |
| Interior Mapping | خلف كل نافذة قريبة غرفة فيها جدران وأثاث ومصباح، بدون مجسمات إضافية. | لا يوجد، تتم أثناء الرسم | المادة <code dir="ltr">M_SgSurface</code> |

خطوات الرسم الخاصة بالمتصفح موجودة في <code dir="ltr">Tools/WebPreview/shaders.js</code>.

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
| صاروخ قصير المدى | زر الماوس الأيمن أو E | B |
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
| أشكال الطائرات | <code dir="ltr">Core/SgAircraft.cpp</code> |
| أشكال السفن والمباني | <code dir="ltr">Core/SgModels.cpp</code> |
| الأراضي والمدن | <code dir="ltr">Core/SgTerrain.cpp</code> و<code dir="ltr">Core/SgScenery.cpp</code> |
| الموسيقى والأصوات | <code dir="ltr">Core/SgAudio.cpp</code> |
| العدادات والقوائم | <code dir="ltr">Core/SgHud.cpp</code> و<code dir="ltr">Core/SgMenus.cpp</code> |
| المواد في Unreal | <code dir="ltr">Content/Python/saltglass_materials.py</code> |
| طريقة عرض اللعبة في Unreal | <code dir="ltr">Unreal/SgDirector.cpp</code> |

المجلدان <code dir="ltr">Core</code> و<code dir="ltr">Unreal</code> موجودان داخل <code dir="ltr">Source/Saltglass</code>.

## حدود معروفة

- أول تشغيل لكل أرض يتأخر حتى ثانية تقريباً أكثر من إعادة التشغيل، لأن المطر يُحاكى في تلك اللحظة.
- الراديو نص فقط، بدون أصوات ممثلين.
- أزرار التحكم ثابتة ولا يمكن تغييرها من داخل اللعبة.
- لم تُقَس السرعة على كرت شاشة حقيقي، لا في Unreal ولا في المتصفح.
- نسخة المتصفح تحفظ التقدم على نفس الجهاز فقط.

## قبل النشر

- الخطوط (B612 و B612 Mono و Alegreya Sans و Marcellus) برخصة SIL Open Font License، ونصوص الرخصة في <code dir="ltr">Content/Fonts</code>.
- رخصة Epic تطلب من الألعاب المصنوعة بـ Unreal Engine عرض إشعار علامتها التجارية. خذ النص الحالي من اتفاقية Epic وأضفه إلى شاشة Credits.
- أسماء الطائرات والصواريخ وأشكالها قد تكون علامات تجارية لشركاتها. اسأل مختصاً عن الإذن قبل بيع اللعبة.
- لم يتحقق أحد من أن اسم SALTGLASS متاح كعلامة تجارية.

</div>
