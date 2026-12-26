"""All texts of the interface. After a change, run tools/make_fonts.py.

Placeholders: {t} time, {n} number, {h} hours, {m} minutes, and in dates {w} weekday,
{d} day, {o} month. Write Arabic normally: the tool joins and orders the letters.
"""
KEYS = ("today tomorrow rain updated not_updated weather timers offline offline_hint press_ok no_timers "
        "ends done min hours hours_min start stop reset low low_hint theme language light dark").split()
SKY = "clear mostly_clear partly overcast fog drizzle rain heavy_rain freezing showers snow storm hail".split()
# Theme order: modern, fun, serious, futuristic, ancient, vintage, orbit


def lang(code, name, texts, days, months, date, row, short, presets, sky, themes, rtl=False):
    texts, days, months = texts.split("|"), days.split("|"), months.split("|")
    presets, sky, themes = presets.split("|"), sky.split("|"), themes.split("|")
    assert [len(x) for x in (texts, days, months, presets, sky, themes)] == [len(KEYS), 7, 12, 6, len(SKY), 7], code
    return dict(code=code, name=name, texts=texts, days=days, months=months, date=date, row=row,
                short=short, presets=presets, sky=sky, themes=themes, rtl=rtl)


LANGUAGES = [
    lang("en", "English",
         "Today|Tomorrow|Rain|Updated {t}|Not updated|Weather|Timers|Weather offline|Check Wi-Fi, then press OK|Press OK to update|No timers|"
         "Ends {t}|Done {t}|{n} min|{n} h|{h}h {m}m|Start|Stop sound|Reset|Battery low|Plug in and press a button|Theme|Language|Light|Dark",
         "Sun|Mon|Tue|Wed|Thu|Fri|Sat",
         "January|February|March|April|May|June|July|August|September|October|November|December",
         "{w} {d} {o}", "{w} {d}", "{d}/{o}", "Tea|Eggs|Pasta|Rice|Oven|Laundry",
         "Clear|Mostly clear|Partly cloudy|Overcast|Fog|Drizzle|Rain|Heavy rain|Freezing rain|Showers|Snow|Thunderstorm|Hail",
         "Modern|Fun|Serious|Futuristic|Ancient|Vintage|Orbit"),
    lang("it", "Italiano",
         "Oggi|Domani|Pioggia|Agg. {t}|Non aggiornato|Meteo|Timer|Meteo offline|Controlla il Wi-Fi, poi premi OK|Premi OK per aggiornare|Nessun timer|"
         "Fine {t}|Scaduto {t}|{n} min|{n} h|{h}h {m}m|Avvia|Ferma suono|Azzera|Batteria scarica|Collega il cavo e premi un tasto|Tema|Lingua|Chiaro|Scuro",
         "Dom|Lun|Mar|Mer|Gio|Ven|Sab",
         "gennaio|febbraio|marzo|aprile|maggio|giugno|luglio|agosto|settembre|ottobre|novembre|dicembre",
         "{w} {d} {o}", "{w} {d}", "{d}/{o}", "Tè|Uova|Pasta|Riso|Forno|Bucato",
         "Sereno|Quasi sereno|Poco nuvoloso|Coperto|Nebbia|Pioviggine|Pioggia|Pioggia forte|Pioggia gelata|Rovesci|Neve|Temporale|Grandine",
         "Moderno|Allegro|Serio|Futuristico|Antico|Vintage|Orbita"),
    lang("es", "Español",
         "Hoy|Mañana|Lluvia|Act. {t}|Sin actualizar|Tiempo|Timers|Tiempo sin conexión|Revisa el Wi-Fi y pulsa OK|Pulsa OK para actualizar|Sin timers|"
         "Fin {t}|Listo {t}|{n} min|{n} h|{h}h {m}m|Iniciar|Parar sonido|Borrar|Batería baja|Conecta el cable y pulsa un botón|Tema|Idioma|Claro|Oscuro",
         "Dom|Lun|Mar|Mié|Jue|Vie|Sáb",
         "enero|febrero|marzo|abril|mayo|junio|julio|agosto|septiembre|octubre|noviembre|diciembre",
         "{w} {d} de {o}", "{w} {d}", "{d}/{o}", "Té|Huevos|Pasta|Arroz|Horno|Colada",
         "Despejado|Casi despejado|Algo nublado|Cubierto|Niebla|Llovizna|Lluvia|Lluvia fuerte|Lluvia helada|Chubascos|Nieve|Tormenta|Granizo",
         "Moderno|Divertido|Serio|Futurista|Antiguo|Vintage|Órbita"),
    lang("fr", "Français",
         "Aujourd’hui|Demain|Pluie|Màj {t}|Non actualisé|Météo|Minuteurs|Météo hors ligne|Vérifiez le Wi-Fi, puis appuyez sur OK|Appuyez sur OK pour actualiser|Aucun minuteur|"
         "Fin {t}|Terminé {t}|{n} min|{n} h|{h}h {m}m|Démarrer|Couper le son|Effacer|Batterie faible|Branchez le câble, puis appuyez sur un bouton|Thème|Langue|Clair|Sombre",
         "Dim|Lun|Mar|Mer|Jeu|Ven|Sam",
         "janvier|février|mars|avril|mai|juin|juillet|août|septembre|octobre|novembre|décembre",
         "{w} {d} {o}", "{w} {d}", "{d}/{o}", "Thé|Œufs|Pâtes|Riz|Four|Lessive",
         "Dégagé|Plutôt dégagé|Peu nuageux|Couvert|Brouillard|Bruine|Pluie|Forte pluie|Pluie verglaçante|Averses|Neige|Orage|Grêle",
         "Moderne|Ludique|Sérieux|Futuriste|Antique|Vintage|Orbite"),
    lang("de", "Deutsch",
         "Heute|Morgen|Regen|Stand {t}|Nicht aktuell|Wetter|Timer|Wetter offline|WLAN prüfen, dann OK drücken|OK drücken zum Aktualisieren|Keine Timer|"
         "Ende {t}|Fertig {t}|{n} Min|{n} Std|{h}h {m}m|Start|Ton aus|Löschen|Akku schwach|Kabel anschließen und Taste drücken|Design|Sprache|Hell|Dunkel",
         "So|Mo|Di|Mi|Do|Fr|Sa",
         "Januar|Februar|März|April|Mai|Juni|Juli|August|September|Oktober|November|Dezember",
         "{w} {d}. {o}", "{w} {d}.", "{d}.{o}.", "Tee|Eier|Pasta|Reis|Ofen|Wäsche",
         "Klar|Meist klar|Leicht bewölkt|Bedeckt|Nebel|Nieselregen|Regen|Starkregen|Gefrierender Regen|Schauer|Schnee|Gewitter|Hagel",
         "Modern|Lustig|Seriös|Futuristisch|Antik|Vintage|Orbit"),
    lang("nl", "Nederlands",
         "Vandaag|Morgen|Regen|Update {t}|Niet bijgewerkt|Weer|Timers|Weer offline|Controleer de wifi en druk op OK|Druk op OK om bij te werken|Geen timers|"
         "Einde {t}|Klaar {t}|{n} min|{n} u|{h}u {m}m|Start|Geluid uit|Wissen|Batterij bijna leeg|Sluit de kabel aan en druk op een knop|Thema|Taal|Licht|Donker",
         "Zo|Ma|Di|Wo|Do|Vr|Za",
         "januari|februari|maart|april|mei|juni|juli|augustus|september|oktober|november|december",
         "{w} {d} {o}", "{w} {d}", "{d}-{o}", "Thee|Eieren|Pasta|Rijst|Oven|Was",
         "Helder|Vrij helder|Licht bewolkt|Bewolkt|Mist|Motregen|Regen|Zware regen|IJzel|Buien|Sneeuw|Onweer|Hagel",
         "Modern|Speels|Serieus|Futuristisch|Antiek|Vintage|Baan"),
    lang("pt", "Português",
         "Hoje|Amanhã|Chuva|Atual. {t}|Desatualizado|Tempo|Timers|Tempo offline|Verifique o Wi-Fi e prima OK|Prima OK para atualizar|Sem timers|"
         "Fim {t}|Pronto {t}|{n} min|{n} h|{h}h {m}m|Iniciar|Parar som|Limpar|Bateria fraca|Ligue o cabo e prima um botão|Tema|Idioma|Claro|Escuro",
         "Dom|Seg|Ter|Qua|Qui|Sex|Sáb",
         "janeiro|fevereiro|março|abril|maio|junho|julho|agosto|setembro|outubro|novembro|dezembro",
         "{w} {d} de {o}", "{w} {d}", "{d}/{o}", "Chá|Ovos|Massa|Arroz|Forno|Roupa",
         "Céu limpo|Quase limpo|Pouco nublado|Encoberto|Nevoeiro|Chuvisco|Chuva|Chuva forte|Chuva gelada|Aguaceiros|Neve|Trovoada|Granizo",
         "Moderno|Divertido|Sério|Futurista|Antigo|Vintage|Órbita"),
    lang("pt-BR", "Português (BR)",
         "Hoje|Amanhã|Chuva|Atual. {t}|Desatualizado|Clima|Timers|Clima offline|Verifique o Wi-Fi e aperte OK|Aperte OK para atualizar|Nenhum timer|"
         "Fim {t}|Pronto {t}|{n} min|{n} h|{h}h {m}m|Iniciar|Parar som|Limpar|Bateria fraca|Conecte o cabo e aperte um botão|Tema|Idioma|Claro|Escuro",
         "Dom|Seg|Ter|Qua|Qui|Sex|Sáb",
         "janeiro|fevereiro|março|abril|maio|junho|julho|agosto|setembro|outubro|novembro|dezembro",
         "{w} {d} de {o}", "{w} {d}", "{d}/{o}", "Chá|Ovos|Massa|Arroz|Forno|Roupa",
         "Céu limpo|Quase limpo|Pouco nublado|Encoberto|Neblina|Garoa|Chuva|Chuva forte|Chuva congelante|Pancadas|Neve|Tempestade|Granizo",
         "Moderno|Divertido|Sério|Futurista|Antigo|Vintage|Órbita"),
    lang("ru", "Русский",
         "Сегодня|Завтра|Дождь|Обн. {t}|Не обновлено|Погода|Таймеры|Нет данных о погоде|Проверьте Wi-Fi и нажмите OK|Нажмите OK, чтобы обновить|Нет таймеров|"
         "До {t}|Готово {t}|{n} мин|{n} ч|{h}ч {m}м|Старт|Выключить звук|Сброс|Батарея разряжена|Подключите кабель и нажмите кнопку|Тема|Язык|Светлая|Тёмная",
         "Вс|Пн|Вт|Ср|Чт|Пт|Сб",
         "января|февраля|марта|апреля|мая|июня|июля|августа|сентября|октября|ноября|декабря",
         "{w} {d} {o}", "{w} {d}", "{d}.{o}", "Чай|Яйца|Паста|Рис|Духовка|Стирка",
         "Ясно|Почти ясно|Малооблачно|Пасмурно|Туман|Морось|Дождь|Сильный дождь|Ледяной дождь|Ливни|Снег|Гроза|Град",
         "Модерн|Весёлая|Строгая|Футуризм|Античная|Винтаж|Орбита"),
    lang("uk", "Українська",
         "Сьогодні|Завтра|Дощ|Онов. {t}|Не оновлено|Погода|Таймери|Немає даних про погоду|Перевірте Wi-Fi і натисніть OK|Натисніть OK, щоб оновити|Немає таймерів|"
         "До {t}|Готово {t}|{n} хв|{n} год|{h}г {m}х|Старт|Вимкнути звук|Скинути|Батарея розряджена|Підключіть кабель і натисніть кнопку|Тема|Мова|Світла|Темна",
         "Нд|Пн|Вт|Ср|Чт|Пт|Сб",
         "січня|лютого|березня|квітня|травня|червня|липня|серпня|вересня|жовтня|листопада|грудня",
         "{w} {d} {o}", "{w} {d}", "{d}.{o}", "Чай|Яйця|Паста|Рис|Духовка|Прання",
         "Ясно|Майже ясно|Мало хмар|Похмуро|Туман|Мряка|Дощ|Сильний дощ|Крижаний дощ|Зливи|Сніг|Гроза|Град",
         "Модерн|Весела|Сувора|Футуризм|Антична|Вінтаж|Орбіта"),
    lang("ja", "日本語",
         "今日|明日|降水確率|更新 {t}|未更新|天気|タイマー|天気を取得できません|Wi-Fiを確認してOKを押してください|OKを押すと更新します|タイマーなし|"
         "終了 {t}|完了 {t}|{n}分|{n}時間|{h}時間{m}分|開始|音を止める|リセット|電池残量が少なくなっています|ケーブルを接続しボタンを押してください|テーマ|言語|ライト|ダーク",
         "日|月|火|水|木|金|土", "1月|2月|3月|4月|5月|6月|7月|8月|9月|10月|11月|12月",
         "{o}{d}日({w})", "{d}日({w})", "{o}/{d}", "お茶|卵|パスタ|ご飯|オーブン|洗濯",
         "快晴|おおむね晴れ|晴れ時々曇り|曇り|霧|霧雨|雨|大雨|着氷性の雨|にわか雨|雪|雷雨|ひょう",
         "モダン|ポップ|シック|未来的|古代|レトロ|オービット"),
    lang("zh-Hans", "简体中文",
         "今天|明天|降水概率|更新于 {t}|未更新|天气|计时器|无法获取天气|请检查 Wi-Fi，然后按 OK|按 OK 更新|没有计时器|"
         "结束 {t}|已结束 {t}|{n}分钟|{n}小时|{h}小时{m}分|开始|停止响铃|重置|电量不足|请连接电源线，然后按任意键|主题|语言|浅色|深色",
         "周日|周一|周二|周三|周四|周五|周六", "1月|2月|3月|4月|5月|6月|7月|8月|9月|10月|11月|12月",
         "{o}{d}日 {w}", "{w} {d}", "{o}/{d}", "茶|鸡蛋|意面|米饭|烤箱|洗衣",
         "晴|大致晴朗|局部多云|阴|雾|毛毛雨|雨|大雨|冻雨|阵雨|雪|雷暴|冰雹",
         "现代|趣味|严肃|未来|古代|复古|轨道"),
    lang("ar", "العربية",
         "اليوم|غدًا|المطر|تحديث {t}|غير محدّث|الطقس|المؤقتات|الطقس غير متاح|تحقق من Wi-Fi ثم اضغط OK|اضغط OK للتحديث|لا توجد مؤقتات|"
         "ينتهي {t}|انتهى {t}|{n} د|{n} س|{h}س {m}د|ابدأ|أوقف الصوت|مسح|البطارية ضعيفة|صل الكابل ثم اضغط أي زر|المظهر|اللغة|فاتح|داكن",
         "الأحد|الاثنين|الثلاثاء|الأربعاء|الخميس|الجمعة|السبت",
         "يناير|فبراير|مارس|أبريل|مايو|يونيو|يوليو|أغسطس|سبتمبر|أكتوبر|نوفمبر|ديسمبر",
         "{w} {d} {o}", "{w} {d}", "{d}/{o}", "شاي|بيض|معكرونة|أرز|فرن|غسيل",
         "صافٍ|صافٍ غالبًا|غائم جزئيًا|غائم|ضباب|رذاذ|مطر|مطر غزير|مطر متجمد|زخات|ثلج|عاصفة رعدية|برد",
         "حديث|مرح|جاد|مستقبلي|قديم|عتيق|مدار", rtl=True),
]
