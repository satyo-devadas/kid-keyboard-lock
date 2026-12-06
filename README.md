# Kid Keyboard Lock

**English** · [עברית](#עברית)

Little kids love banging on the keyboard, but one wrong key and the media player opens, a window closes, or something worse happens. **Kid Keyboard Lock** lets a young child type freely in Notepad while everything else on the computer is locked away.

<p align="center"><img src="docs/buttons.png" alt="Lock button: off, on, and while holding to unlock" width="312"></p>

## Download

- **Microsoft Store:** coming soon (recommended, installs without any warning)
- **Direct download:** [latest release](../../releases/latest). Unzip and run `KidKeyboardLock.exe`; nothing to install.

> The direct download isn't digitally signed yet, so Windows may show **"Windows protected your PC"** the first time. Click **More info → Run anyway**.

Requires Windows 10 or 11 (64-bit).

## How to use

1. Run the app. A round **grey button with an open lock** appears in the bottom-right corner of the screen, just above the clock, plus a matching icon in the system tray. Blocking starts **off**, so you can set things up first.
2. Open Notepad.
3. **Click the button once.** It turns **red with a closed lock**: blocking is on, and Notepad is brought to the front.
4. To turn blocking off, **press and hold the button for 3 seconds**. A yellow ring fills up while you hold; letting go early does nothing.
5. **Right-click the button** to switch the keyboard language (e.g. English ↔ Hebrew). Harmless, so it works even while blocking is on.
6. To quit, turn blocking off, then right-click the tray icon → **Quit**.

## What's blocked while it's on

| Allowed | Blocked |
|---|---|
| Letters, numbers, punctuation | Windows key, Alt, Ctrl, Tab, Esc, Caps Lock |
| Space, Enter, Backspace, Shift | F1–F12, arrows, Home/End, Delete, Print Screen |
| Scroll wheel inside Notepad | Media, volume, browser and launch keys |
| Left/right click **on the lock button only** | All other mouse clicks, including inside Notepad |

Also:
- Keys only reach **Notepad**. If any other window somehow comes to the front, all keys are blocked.
- The Sticky Keys / Filter Keys pop-ups (pressing Shift 5 times, holding Right Shift) are switched off while blocking is on and restored afterwards.
- Works with any keyboard and mouse: laptop keyboards, wireless keyboards with built-in trackpads, etc.

## Known limits

- **Ctrl+Alt+Del** can't be blocked; Windows doesn't allow it. That's also a handy way out.
- Some laptop top-row keys are handled by the laptop's hardware and can't be blocked, typically brightness, mic mute and airplane mode.
- A keyboard **sleep/power key** can't be blocked by apps. Set it to "Do nothing" in Windows power settings if needed.
- **Touchpad gestures** (three/four-finger swipes) are handled by Windows itself. You can turn them off in Settings → Bluetooth & devices → Touchpad.
- Some vendor software (e.g. keys handled by a keyboard's companion app) may bypass the block.

## Privacy

The app collects nothing, stores nothing, and never connects to the internet. It only watches keys and clicks in order to block them, and only while blocking is on. See the full [privacy policy](PRIVACY.md).

## Building from source

Plain C and the Win32 API, no dependencies. Cross-compile from Linux or WSL:

```sh
sudo apt install gcc-mingw-w64-x86-64
./build.sh           # -> build/KidKeyboardLock.exe
./build.sh --msix    # also builds the unsigned Store package
```

`tools/make_assets.py` regenerates the icon and Store logos from the same drawing code the app uses.

## License

[MIT](LICENSE)

---

<div dir="rtl">

## עברית

ילדים קטנים אוהבים להקליד על המקלדת, אבל מקש אחד לא נכון, ונגן המדיה נפתח, חלון נסגר או שקורה משהו גרוע יותר. **Kid Keyboard Lock** מאפשרת לילד להקליד בחופשיות בפנקס הרשימות (Notepad), בזמן ששאר המחשב נעול.

### הורדה

- **Microsoft Store:** בקרוב (מומלץ, מתקין בלי שום אזהרה)
- **הורדה ישירה:** [הגרסה האחרונה](../../releases/latest). מחלצים את קובץ ה-zip ומריצים את `KidKeyboardLock.exe`, בלי התקנה.

> ההורדה הישירה עדיין לא חתומה דיגיטלית, ולכן בהפעלה הראשונה Windows עלולה להציג את ההודעה **"Windows protected your PC"**. לוחצים על **More info** ואז על **Run anyway**.

נדרש Windows 10 או 11 (64 ביט).

### איך משתמשים

1. מפעילים את האפליקציה. בפינה הימנית התחתונה של המסך, ממש מעל השעון, מופיע **כפתור עגול אפור עם מנעול פתוח**, ולצידו אייקון תואם במגש המערכת. החסימה מתחילה **כבויה**, כך שאפשר להתארגן קודם.
2. פותחים את פנקס הרשימות.
3. **לוחצים פעם אחת על הכפתור.** הוא הופך **לאדום עם מנעול סגור**: החסימה פעילה, ופנקס הרשימות עובר לקדמת המסך.
4. כדי לכבות את החסימה, **לוחצים על הכפתור ומחזיקים 3 שניות**. בזמן ההחזקה מתמלאת טבעת צהובה; עזיבה מוקדמת לא עושה כלום.
5. **לחיצה ימנית על הכפתור** מחליפה את שפת המקלדת (למשל עברית ↔ אנגלית). זה לא מזיק, ולכן עובד גם כשהחסימה פעילה.
6. כדי לצאת, מכבים את החסימה, ואז לחיצה ימנית על האייקון במגש המערכת ← **Quit**.

### מה חסום כשהחסימה פעילה

| מותר | חסום |
|---|---|
| אותיות, ספרות, סימני פיסוק | מקש Windows, ‏Alt, ‏Ctrl, ‏Tab, ‏Esc, ‏Caps Lock |
| רווח, Enter, ‏Backspace, ‏Shift | F1–F12, חיצים, Home/End, ‏Delete, ‏Print Screen |
| גלגלת העכבר בתוך פנקס הרשימות | מקשי מדיה, עוצמת קול, דפדפן והפעלת תוכנות |
| לחיצה שמאלית/ימנית **על כפתור המנעול בלבד** | כל שאר הלחיצות, כולל בתוך פנקס הרשימות |

בנוסף:
- ההקשות מגיעות **רק לפנקס הרשימות**. אם חלון אחר מגיע איכשהו לקדמת המסך, כל המקשים נחסמים.
- החלונות הקופצים של Sticky Keys ו-Filter Keys (לחיצה על Shift חמש פעמים, החזקה של Shift הימני) מושבתים בזמן החסימה ומוחזרים אחריה.
- עובד עם כל מקלדת ועכבר: מקלדות של מחשבים ניידים, מקלדות אלחוטיות עם משטח מגע מובנה ועוד.

### מגבלות ידועות

- את **Ctrl+Alt+Del** אי אפשר לחסום, כי Windows לא מאפשרת זאת. זו גם דרך יציאה נוחה.
- חלק ממקשי השורה העליונה במחשבים ניידים מטופלים בחומרה ואי אפשר לחסום אותם, בדרך כלל בהירות, השתקת מיקרופון ומצב טיסה.
- **מקש שינה/כיבוי** במקלדת לא ניתן לחסימה על ידי אפליקציות. אפשר להגדיר אותו ל-"Do nothing" בהגדרות צריכת החשמל של Windows.
- **מחוות של משטח המגע** (החלקה בשלוש או ארבע אצבעות) מטופלות על ידי Windows עצמה. אפשר לכבות אותן בהגדרות ← Bluetooth & devices ← Touchpad.
- תוכנות של יצרני מקלדות (למשל מקשים שמטופלים באפליקציה הנלווית של המקלדת) עלולות לעקוף את החסימה.

### פרטיות

האפליקציה לא אוספת שום מידע, לא שומרת שום דבר ולא מתחברת לאינטרנט. היא מאזינה למקשים וללחיצות רק כדי לחסום אותם, ורק כשהחסימה פעילה.

### רישיון

[MIT](LICENSE)

</div>
