# KWin GNOME Touchpad Gestures (`kwin-gnome-gestures`)

KDE Plasma 6 (**Wayland**) için **gerçek 1:1 parmak takipli GNOME tarzı dokunmatik yüzey (touchpad) hareketleri**, **4 parmak pencere yönetimi**, **3 parmak kıstırma (pinch)** ve **otomatik KWin güncelleme izleyicisi** sunan yerel KWin C++ eklentisi ve Sistem Ayarları (KCM) modülü.

> **Neden ayrı bir KWin eklentisi?**
> `libinput-gestures` veya kısayol tetikleyici araçlar eşik geçilince animasyonu sonradan başlatır. `kwin-gnome-gestures`, doğrudan KWin'in `InputEventFilter` katmanına bağlanarak **3 parmak dikey ve yatay hareketleri KWin'in GPU hızlandırmalı yerel 1:1 Overview, Grid View ve Slide animasyonlarına köprüler**. Parmağını ne kadar itersen ekran tam o oranda kayar; yarıda bırakırsan elastik olarak geri döner.

---

## Başka Bir KDE Plasma 6 Bilgisayarında Tek Komutla Kurulum

Fedora, Arch / EndeavourOS / CachyOS, Ubuntu / Kubuntu / KDE Neon ve openSUSE Tumbleweed üzerinde dağıtımı ve eksik derleme paketlerini **otomatik algılar**, derler, kurar, KWin'de etkinleştirir ve otomatik KWin güncelleme izleyicisini açar:

```bash
git clone https://github.com/akdrhmz/kwin-gnome-gestures.git
cd kwin-gnome-gestures
./kur.sh
```

> **Notlar:**
> - İlk kurulumda yalnızca eksik derleme paketleri (`kwin-devel` / `kwin-dev` vb.) ve sistem Qt6 eklenti bağlantısı (symlink) için bir kez yetkilendirme şifresi sorar.
> - Kurulum bitince eklenti mevcut oturumda KWin'e canlı yüklenir. Nadiren KWin yeniden başlatma gerekirse bir kez oturumu kapatıp açman yeterlidir.
> - Derleme paketleri zaten kuruluysa paket kontrolünü atlamak için: `./kur.sh --no-deps`

---

## Varsayılan Hareketler

### 1. 3 Parmak — GNOME 1:1 Akışı

| Hareket | Davranış | 1:1 Takip |
| :--- | :--- | :---: |
| **3 parmak yukarı** | **Genel Bakış (Overview)** açar | Evet (1:1) |
| **Genel Bakış açıkken tekrar 3 parmak yukarı** | **Masaüstü Izgarası (Grid View)** *(ayarlardan Uygulama Izgarası / AppGrid seçilebilir)* | Evet (1:1) |
| **Genel Bakış / Izgara açıkken 3 parmak aşağı** | Aşama aşama geri kapatır | Evet (1:1) |
| **Normal masaüstünde 3 parmak aşağı** | **Masaüstünü Göster (Peek at Desktop)** *(ayarlardan AppGrid, Expose veya Grid View seçilebilir)* | — |
| **3 parmak sağa / sola** | **Sanal Masaüstleri** arasında kayarak geçiş *(tek masaüstü varsa ayarlardan Alt+Tab yapılabilir)* | Evet (1:1) |

### 2. 4 Parmak — Pencere Yönetimi *(Ayarlardan kapatılırsa KWin varsayılanına döner)*

| Hareket | Varsayılan Aksiyon |
| :--- | :--- |
| **4 parmak yukarı** | Aktif pencereyi **Büyüt (Maximize)** |
| **4 parmak aşağı** | **Tam Ekrandan Çık → Geri Al → Küçült** (kademeli) |
| **4 parmak sola** | Aktif pencereyi **Sola Yasla (Quick Tile Left)** |
| **4 parmak sağa** | Aktif pencereyi **Sağa Yasla (Quick Tile Right)** |

### 3. 3 Parmak Kıstırma (Pinch)

| Hareket | Varsayılan Aksiyon | 1:1 Takip |
| :--- | :--- | :---: |
| **3 parmak kıstırma (içe)** | **Genel Bakış (Overview)** | Evet (1:1) |
| **3 parmak açma (dışa)** | **Masaüstünü Göster (Peek at Desktop)** | — |

### 4. GNOME Fiziği ve Özelleştirme

*Sistem Ayarları → Pencere Yönetimi → Masaüstü Efektleri → **GNOME Touchpad Gestures*** yanındaki ayar simgesinden tüm hareketler canlı olarak değiştirilebilir:

- **Akıllı Eksen Kilidi:** Hareket yönü ilk ~6 px içinde kilitlenir; yatay kaydırırken dikey titreme (veya tersi) tamamen engellenir.
- **Hassasiyet Çarpanı:** Dikey (`1.20x`) ve yatay (`1.15x`) 1:1 hassasiyet ayrı ayrı ayarlanabilir.
- **Yön Çevirme:** Dikey ve yatay doğal kaydırma yönü bağımsız olarak ters çevrilebilir.
- **Seçilebilir Aksiyonlar:** Genel Bakış (1:1), Masaüstü Izgarası (1:1), Uygulama Izgarası / Başlatıcı (AppGrid / Kickoff), Tüm Pencereleri Göster (Expose), Masaüstünü Göster, Pencereyi Büyüt, Geri Al / Küçült, Tam Ekran, Sola/Sağa Yasla, Pencereyi Önceki/Sonraki Masaüstüne Taşı, Önceki/Sonraki Pencere, Pencereyi Kapat, KRunner.

---

## KWin Güncellemelerinde Otomatik & Zahmetsiz Bakım

KWin C++ efekt eklentileri KWin'in tam sürüm ABI'sine (`EffectPluginFactory<sürüm>`) bağlıdır. KWin güncellendiğinde (ör. `6.8.4 → 6.8.5` veya `6.9.0`) elin değmeden güncel kalması için kurulumla birlikte **otomatik izleyici** devreye girer:

1. Eklenti `~/.local` altına derlenir ve sistem Qt6 plugin dizinine bir kez sembolik bağ (symlink) verilir.
2. `gnome-gestures-watch.path` (systemd kullanıcı birimi) `/usr/bin/kwin_wayland` ve `/usr/include/kwin/config-kwin.h` dosyalarını izler.
3. Sistem güncellemesiyle KWin sürümü değiştiğinde `gnome-gestures-watch.service` arka planda çalışır:
   - **Root şifresi sormadan** `~/.local` altına yeni KWin sürümü için yeniden derler,
   - KWin içinde canlı yeniden yükler,
   - Masaüstü bildirimiyle bilgi verir.

### Yönetim CLI Komutları (`gnome-gestures`)

| Komut | Ne Yapar? |
| :--- | :--- |
| `gnome-gestures durum` | KWin sürümü, `kwin-devel` başlık sürümü, eklenti ABI uyumu, canlı yüklenme ve systemd izleyici durumunu gösterir |
| `gnome-gestures guncelle` | KWin güncellemesi veya yeni sürüm sonrası eklentiyi yeniden derleyip KWin'e canlı yükler |
| `gnome-gestures ayarlar` | Sistem Ayarları → Masaüstü Efektleri penceresini açar |
| `gnome-gestures derleme-hazirla` | Bulunduğun dağıtım için gerekli derleme paketlerini kurar |
| `gnome-gestures kur` | Sıfırdan kurulumu çalıştırır |
| `gnome-gestures kaldir` | Eklentiyi KWin'den indirir, systemd izleyicisini, symlink'leri ve tüm dosyaları temizler |

---

## Dağıtım Bazlı Manuel Bağımlılıklar

`./kur.sh` bunları otomatik kurar; elle kurmak istersen:

### Fedora / Nobara (Plasma 6)
```bash
sudo dnf5 install -y git cmake extra-cmake-modules gcc-c++ kwin-devel \
  qt6-qtbase-devel qt6-qtbase-private-devel qt6-qtdeclarative-devel \
  kf6-kcmutils-devel kf6-kconfig-devel kf6-kconfigwidgets-devel \
  kf6-kcoreaddons-devel kf6-kglobalaccel-devel kf6-ki18n-devel \
  kf6-kwindowsystem-devel wayland-devel libdrm-devel libepoxy-devel
```

### Arch Linux / EndeavourOS / CachyOS / Manjaro
```bash
sudo pacman -S --needed git cmake extra-cmake-modules base-devel kwin \
  qt6-base qt6-declarative kcmutils kconfig kconfigwidgets \
  kcoreaddons kglobalaccel ki18n kwindowsystem wayland libdrm libepoxy
```

### Ubuntu / Kubuntu / KDE Neon (Plasma 6)
```bash
sudo apt update && sudo apt install -y git cmake extra-cmake-modules g++ kwin-dev \
  qt6-base-dev qt6-base-private-dev qt6-declarative-dev \
  libkf6kcmutils-dev libkf6config-dev libkf6configwidgets-dev \
  libkf6coreaddons-dev libkf6globalaccel-dev libkf6i18n-dev \
  libkf6windowsystem-dev libwayland-dev libdrm-dev libepoxy-dev
```

### openSUSE Tumbleweed
```bash
sudo zypper install -y git cmake extra-cmake-modules gcc-c++ kwin6-devel \
  qt6-base-devel qt6-qtbase-private-devel qt6-declarative-devel \
  kf6-kcmutils-devel kf6-kconfig-devel kf6-kconfigwidgets-devel \
  kf6-kcoreaddons-devel kf6-kglobalaccel-devel kf6-ki18n-devel \
  kf6-kwindowsystem-devel wayland-devel libdrm-devel epoxy-devel
```

---

## Sorun Giderme

- **3 parmak sağa/sola masaüstü değiştirmiyor:** *Sistem Ayarları → Sanal Masaüstleri* altında en az 2 sanal masaüstü ekli olduğundan emin ol (veya eklenti ayarlarından *"Tek masaüstü varken 3 parmak sağ/sol → Pencere Değiştir"* seçeneğini aç).
- **KWin güncellemesinden sonra hareketler eski haline döndü:** Terminalde `gnome-gestures durum` ile ABI uyumuna bak; `kwin-devel` paketi de güncellendikten sonra `gnome-gestures guncelle` çalıştır.
- **Eklenti Masaüstü Efektleri listesinde görünmüyor:** `gnome-gestures durum` çıktısındaki sistem plugin yolunu kontrol et ve bir kez oturumu kapatıp aç.
- **Sadece Wayland'de mi çalışır?** Evet, çoklu parmak touchpad hareketleri KWin Wayland oturumunda desteklenir.

---

## Lisans

GPL-2.0-or-later
