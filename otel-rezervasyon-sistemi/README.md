# Otel Rezervasyon Sistemi (Azure Lagoon Resort)

Otel personeli için oda, müşteri ve rezervasyon yönetimi programıdır. C11 diliyle yazılmıştır. Ek kütüphane veya veritabanı gerekmez.

Program iki şekilde kullanılır:

- **Web paneli:** Tarayıcıda açılır.
- **Konsol uygulaması:** Terminalde menüyle çalışır.

İkisi de `data/` klasöründeki aynı kayıtları kullanır. İkisini aynı anda çalıştırmayın.

## Özellikler

- Oda ekleme, listeleme ve oda durumu yönetimi (Müsait, Dolu, Bakımda)
- Müşteri kaydı ve arama
- Rezervasyon oluşturma ve otomatik ücret hesaplama
- Aynı odaya çakışan tarihte rezervasyon yapılmasını engelleme
- Check-in, check-out ve iptal

Oda durumunu elle değiştirme ve müşteri arama yalnızca web panelinde vardır.

## Nasıl Çalıştırılır?

### 1. Derleyiciyi kurun (bir kez)

| Sistem | Yapılacak |
|---|---|
| macOS | Terminalde `xcode-select --install` yazın |
| Ubuntu / Debian | Terminalde `sudo apt install build-essential` yazın |
| Windows | MinGW-w64 (GCC) kurun ve `gcc` komutunu PATH'e ekleyin |

### 2. Projeyi indirin

Bu sayfada **Code > Download ZIP** seçeneğine tıklayın ve ZIP dosyasını açın. Sonra terminalde proje klasörüne girin. `Makefile` bu klasörde olmalıdır.

```bash
cd proje-klasorunun-yolu
```

### 3. Web panelini açın

macOS / Linux:

```bash
make web
```

Windows (PowerShell):

```powershell
gcc -std=c11 -Iinclude src/models.c src/file_manager.c src/hotel_service.c src/server.c -o otel_panel.exe -lws2_32
.\otel_panel.exe
```

Terminalde `Panel hazir: http://localhost:8080` yazısını görünce tarayıcıda <http://localhost:8080> adresini açın.

Terminali kapatmayın. Paneli durdurmak için terminalde `Ctrl + C` tuşlarına basın.

### Konsol uygulamasını açmak isterseniz

macOS / Linux:

```bash
make run
```

Windows (PowerShell):

```powershell
gcc -std=c11 -Iinclude src/models.c src/file_manager.c src/hotel_service.c src/menu.c src/main.c -o otel_rezervasyon.exe
.\otel_rezervasyon.exe
```

Menüden bir rakam yazıp Enter'a basın. Çıkmak için `0` yazın.

## Testler (macOS / Linux)

```bash
make test
```

Başarılı sonuç: `[BASARILI] Tum servis ve is kurali testleri gecti.`

## Klasör Yapısı

```text
├── include/            Başlık dosyaları (.h)
├── src/
│   ├── models.c        Veri yapıları, tarih ve metin işlemleri
│   ├── file_manager.c  Dosya okuma ve yazma
│   ├── hotel_service.c Rezervasyon kuralları
│   ├── menu.c          Konsol menüsü
│   ├── main.c          Konsol uygulamasının başlangıcı
│   └── server.c        Web paneli sunucusu
├── web/index.html      Web paneli sayfası
├── data/               Örnek kayıtlar
├── tests/              Birim testleri
└── Makefile            Derleme komutları
```

## Sorun Giderme

| Sorun | Çözüm |
|---|---|
| `make` veya `gcc` bulunamadı | 1. adımdaki derleyiciyi kurun |
| `Veri klasoru bulunamadi` | Programı proje klasöründen çalıştırın |
| `Panel sayfası bulunamadı` | Programı proje klasöründen çalıştırın |
| `8080 portu kullanilamiyor` | Açık kalan eski paneli kapatın |
| `Kayıtlar yüklenemedi` | `index.html` dosyasını çift tıklayarak açmayın, 3. adımı uygulayın |

## Notlar

- `data/` içindeki kişiler ve numaralar örnektir. Gerçek müşteri bilgilerini GitHub'a yüklemeyin.
- Panel yalnızca çalıştığı bilgisayardan açılır. Kullanıcı girişi yoktur.
- Kayıtlar şifrelenmeden düz metin olarak saklanır.
