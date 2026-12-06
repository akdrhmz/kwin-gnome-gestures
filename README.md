# KWin GNOME Touchpad Gestures & Kontrol Merkezi (`v2.0`)

KDE Plasma 6 (**Wayland**) için **tek çatı altında**, dağınık eklenti kalabalığı olmadan çalışan yerel **KWin C++ eklentisi**, **5 sekmeli Kontrol Merkezi (`gnome-gestures-center`)**, **Sistem Ayarları (KCM) modülü** ve **şifresiz otomatik KWin güncelleme izleyicisi**.

GNOME, macOS, Windows 11, Hyprland, COSMIC ve Niri'nin en kullanışlı fikirlerini **bağımsız açılıp kapanabilen modüller** olarak birleştirir.

---

## Başka Bir KDE Plasma 6 Bilgisayarında Tek Komutla Kurulum

Fedora, Arch / EndeavourOS / CachyOS, Ubuntu / Kubuntu / KDE Neon ve openSUSE Tumbleweed üzerinde dağıtımı ve eksik derleme paketlerini **otomatik algılar**, derler, kurar, Kontrol Merkezi kısayolunu ekler, KWin'de etkinleştirir ve otomatik KWin güncelleme izleyicisini açar:

```bash
git clone https://github.com/akdrhmz/kwin-gnome-gestures.git
cd kwin-gnome-gestures
./kur.sh
```

> **Notlar:**
> - İlk kurulumda yalnızca eksik derleme paketleri (`kwin-devel` / `kwin-dev` vb.) ve sistem Qt6 eklenti bağlantısı (symlink) için bir kez yetkilendirme sorar.
> - Kurulum bitince eklenti mevcut oturumda KWin'e canlı yüklenir; Uygulama Menüsünde **GNOME Touchpad Kontrol Merkezi** olarak görünür (veya terminalden `gnome-gestures ayarlar`).
> - Derleme paketleri zaten kuruluysa: `./kur.sh --no-deps`

---

## Tek Kontrol Merkezi — 5 Sekmeli Yapı

Hem **Uygulama Menüsü → GNOME Touchpad Kontrol Merkezi** (bağımsız `gnome-gestures-center` uygulaması) hem de **Sistem Ayarları → Masaüstü Efektleri → GNOME Touchpad Gestures** içinden açılır. Her özellik birbirinden bağımsız açılıp kapatılabilir.

### 1. Profiller & Modüller (Tek Tıkla Hazır Düzen)
- **GNOME 40+ Akışı:** 3 parmak 1:1 Genel Bakış / Izgara / Sanal Masaüstü + Dinamik Çalışma Alanları + 4 parmak pencere yönetimi + 3 parmak Hold (Başlatıcı).
- **macOS Trackpad:** 3 parmak Genel Bakış/Masaüstü + 3 parmak Kıstırma (içe Overview, dışa Masaüstü) + 3 parmak Hold (KRunner/Spotlight) + 4 parmak Canlı Ses Sürgüsü & Canlı Alt+Tab + Yaylı Animasyonlar.
- **Windows 11 Precision:** 3 parmak Genel Bakış / Masaüstünü Göster + Canlı Alt+Tab (Hold-to-Switch) + 4 parmak pencere yönetimi.
- **Güç Kullanıcısı (Tam Paket):** GNOME 1:1 + Dinamik Çalışma Alanları + Yaylı Animasyonlar + Canlı Ses Sürgüsü + Canlı Alt+Tab + Tarayıcı Sekme Kuralları + Hold KRunner.

### 2. Dokunmatik Yüzey Hareketleri
- **3 Parmak GNOME 1:1 Akışı:**
  - **Yukarı:** 1:1 Genel Bakış (Overview) → açıkken tekrar yukarı: 1:1 Masaüstü Izgarası veya Uygulama Izgarası (AppGrid/Başlatıcı).
  - **Aşağı:** Overview/Izgara açıkken 1:1 geri kapatır; normal masaüstündeyken Masaüstünü Göster (veya seçtiğin aksiyon).
  - **Sağa / Sola:** 1:1 Sanal Masaüstü geçişi (tek masaüstü varsa Pencere Değiştir veya Canlı Alt+Tab).
- **4 Parmak Hareketleri (Mod Seçenekli):**
  - **Dikey mod:** Özel Yukarı/Aşağı (varsayılan: Büyüt / Geri Al-Küçült) **veya** **1:1 Canlı Ses Sürgüsü (Plasma OSD'li)** **veya** **1:1 Canlı Parlaklık Sürgüsü (PowerDevil D-Bus + OSD)**.
  - **Yatay mod:** Özel Sola/Sağa (varsayılan: Sola/Sağa Yasla) **veya** **Canlı Alt+Tab (Windows 11 Hold-to-Switch)** **veya** **Sürekli Sekme Değiştir** **veya** **1:1 Canlı Parlaklık / Ses Sürgüsü** *(böylece 4 parmak dikey Ses + 4 parmak yatay Parlaklık birlikte kullanılabilir)*.
- **3/4 Parmak Basılı Tutma (Hold Gesture):** Parmağını touchpad'de sabit tutunca (varsayılan 450 ms) KRunner (Spotlight) veya seçtiğin aksiyon açılır.
- **3 Parmak Kıstırma (Pinch):** İçe kıstırma → 1:1 Genel Bakış; dışa açma → Masaüstünü Göster.

### 3. Uygulama Bazlı Kurallar
- Firefox, Edge, Chrome, Brave, VS Code, Kate, Konsole, Dolphin gibi uygulamalarda seçtiğin parmak sayısıyla (3 veya 4) yatay kaydırmak **Sekme Değiştir (`Ctrl+Tab` / `Ctrl+Shift+Tab`)** veya **Geri/İleri (`Alt+Sol/Sağ`)** olarak çalışır. Uygulama listesi arayüzden düzenlenebilir.

### 4. Masaüstü & Görsel Modüller *(Hepsi Ayrı Aç/Kapa)*
- **GNOME Dinamik Çalışma Alanları:** Son masaüstüne pencere açınca otomatik 1 boş masaüstü ekler; pencereler kapanınca sondaki fazla boş masaüstlerini temizler (min/max masaüstü ayarlı).
- **Yaylı (Spring) Pencere Animasyonları (Hyprland Tarzı):** Pencereler açılırken/geri gelirken hafif elastik yay fiziği uygular (boşta %0 CPU/GPU; süre ve yaylanma şiddeti ayarlı).
- **Akıllı Pencere Döşeme (Opsiyonel — varsayılan kapalı):** Aktif masaüstündeki pencereleri estetik kenar boşluklarıyla (`gap`) otomatik düzenler: **Ana Pencere + Yığın (COSMIC/Hyprland)** veya **Yatay Sütun Şeridi (Niri Tarzı)**. Dışlanan uygulamalar (hesap makinesi, ayarlar vb.) serbest kalır.

### 5. Fizik & Ayrı Opsiyonel Ek Modüller
- **GNOME Fiziği:** Akıllı eksen kilidi (çapraz titremeyi engeller), dikey/yatay 1:1 hassasiyet çarpanı, sürgü adım mesafesi ve yön çevirme.
- **Ayrı Ek Modüller (Kontrol Merkezi'nden tek tıkla ayrı kur / aç / kapat / kaldır):**
  - **Niri Tam Kaydırılabilir Şerit (`Karousel` KWin Script):** Touchpad eklentisinden bağımsız olarak kurulup açılıp kapatılabilir.
  - **Dolphin Zengin Dosya Önizleme (Quick Look Desteği):** `ffmpegthumbs` ve `kdegraphics-thumbnailers` paketlerini kurup Dolphin Bilgi/Önizleme panelini (`F11`) hazırlar.

---

## KWin Güncellemelerinde Şifresiz Otomatik Bakım

KWin C++ eklentileri KWin'in tam sürüm ABI'sine (`EffectPluginFactory<sürüm>`) bağlıdır. Kurulumla birlikte gelen `systemd --user` izleyicisi bunu tamamen zahmetsiz hâle getirir:

1. Eklenti `~/.local` altına derlenir ve sistem Qt6 plugin dizinine bir defalık sembolik bağ (symlink) verilir.
2. `gnome-gestures-watch.path` (`/usr/bin/kwin_wayland` ve `/usr/include/kwin/config-kwin.h` dosyalarını izler) KWin güncellendiğinde otomatik tetiklenir.
3. `gnome-gestures-watch.service` arka planda **root şifresi sormadan** yeni KWin sürümü için eklentiyi ve Kontrol Merkezi'ni yeniden derler, canlı yükler ve bildirim gönderir.

### CLI Komutları (`gnome-gestures`)

| Komut | Ne Yapar? |
| :--- | :--- |
| `gnome-gestures ayarlar` | Sekmeli **GNOME Touchpad Kontrol Merkezi** penceresini açar |
| `gnome-gestures durum` | KWin sürümü, `kwin-devel` başlık sürümü, ABI uyumu, canlı yüklenme ve systemd izleyici durumunu gösterir |
| `gnome-gestures guncelle` | KWin güncellemesi veya yeni sürüm sonrası yeniden derleyip KWin'e canlı yükler |
| `gnome-gestures ekler karousel [durum\|kur\|ac\|kapat\|kaldir]` | Niri kaydırılabilir şerit (`Karousel` KWin betiği) ayrı kur/aç/kapat/kaldır |
| `gnome-gestures ekler onizleme [durum\|kur]` | Dolphin zengin önizleme desteğini kontrol eder veya kurar |
| `gnome-gestures derleme-hazirla` | Dağıtıma uygun derleme paketlerini kurar |
| `gnome-gestures kaldir` | Eklentiyi, Kontrol Merkezi'ni, izleyiciyi ve tüm dosyaları temizler |

---

## Dağıtım Bazlı Manuel Bağımlılıklar

`./kur.sh` bunları otomatik kurar; elle kurmak istersen:

- **Fedora / Nobara:** `sudo dnf5 install -y git cmake extra-cmake-modules gcc-c++ kwin-devel qt6-qtbase-devel qt6-qtbase-private-devel qt6-qtdeclarative-devel kf6-kcmutils-devel kf6-kconfig-devel kf6-kconfigwidgets-devel kf6-kcoreaddons-devel kf6-kglobalaccel-devel kf6-ki18n-devel kf6-kwindowsystem-devel wayland-devel libdrm-devel libepoxy-devel`
- **Arch / EndeavourOS / CachyOS / Manjaro:** `sudo pacman -S --needed git cmake extra-cmake-modules base-devel kwin qt6-base qt6-declarative kcmutils kconfig kconfigwidgets kcoreaddons kglobalaccel ki18n kwindowsystem wayland libdrm libepoxy`
- **Ubuntu / Kubuntu / KDE Neon:** `sudo apt update && sudo apt install -y git cmake extra-cmake-modules g++ kwin-dev qt6-base-dev qt6-base-private-dev qt6-declarative-dev libkf6kcmutils-dev libkf6config-dev libkf6configwidgets-dev libkf6coreaddons-dev libkf6globalaccel-dev libkf6i18n-dev libkf6windowsystem-dev libwayland-dev libdrm-dev libepoxy-dev`
- **openSUSE Tumbleweed:** `sudo zypper install -y git cmake extra-cmake-modules gcc-c++ kwin6-devel qt6-base-devel qt6-qtbase-private-devel qt6-declarative-devel kf6-kcmutils-devel kf6-kconfig-devel kf6-kconfigwidgets-devel kf6-kcoreaddons-devel kf6-kglobalaccel-devel kf6-ki18n-devel kf6-kwindowsystem-devel wayland-devel libdrm-devel epoxy-devel`

---

## Lisans

GPL-2.0-or-later
