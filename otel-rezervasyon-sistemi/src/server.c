/* Web paneli icin yerel sunucu. Yalnizca 127.0.0.1 dinler, is kurallari hotel_service'ten gelir. */
#define _DEFAULT_SOURCE
#include "hotel_service.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <winsock2.h>
#define KAPAT closesocket
#else
#include <arpa/inet.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#define KAPAT close
#endif

static void gonder(int s, const char *p, size_t n) {
    while (n > 0) {
        int k = (int)send(s, p, (int)n, 0);
        if (k <= 0) return;
        p += k; n -= (size_t)k;
    }
}
static void yaz(int s, const char *p) { gonder(s, p, strlen(p)); }
static void baslik(int s, const char *durum, const char *tip) {
    char b[256];
    snprintf(b, sizeof b, "HTTP/1.1 %s\r\nContent-Type: %s; charset=utf-8\r\n"
             "Cache-Control: no-store\r\nConnection: close\r\n\r\n", durum, tip);
    yaz(s, b);
}
static void json_metin(int s, const char *m) {
    yaz(s, "\"");
    for (; *m; m++) {
        unsigned char c = (unsigned char)*m;
        char b[8] = { (char)c, 0 };
        if (c == '"' || c == '\\') snprintf(b, sizeof b, "\\%c", c);
        else if (c < 32) snprintf(b, sizeof b, "\\u%04x", c);
        yaz(s, b);
    }
    yaz(s, "\"");
}

static void veri_gonder(int s) {
    int no = 0, nm = 0, nr = 0;
    Oda *o = servis_odalari_getir(&no);
    Musteri *m = servis_musterileri_getir(&nm);
    Rezervasyon *r = servis_rezervasyonlari_getir(&nr, 0);
    char b[512];
    if (!o || !m || !r) {
        baslik(s, "500 Internal Server Error", "application/json");
        yaz(s, "{}");
    } else {
        baslik(s, "200 OK", "application/json");
        yaz(s, "{\"rooms\":[");
        for (int i = 0; i < no; i++) {
            snprintf(b, sizeof b, "%s{\"id\":%d,\"no\":\"%d\",\"kap\":%d,\"ucret\":%.2f,\"tip\":",
                     i ? "," : "", o[i].id, o[i].oda_no, o[i].kapasite, o[i].gecelik_ucret);
            yaz(s, b); json_metin(s, o[i].oda_tipi);
            yaz(s, ",\"durum\":"); json_metin(s, o[i].durum); yaz(s, "}");
        }
        yaz(s, "],\"customers\":[");
        for (int i = 0; i < nm; i++) {
            snprintf(b, sizeof b, "%s{\"id\":%d,\"ad\":", i ? "," : "", m[i].id);
            yaz(s, b); json_metin(s, m[i].ad_soyad);
            yaz(s, ",\"tel\":"); json_metin(s, m[i].telefon);
            yaz(s, ",\"kimlik\":"); json_metin(s, m[i].kimlik_no); yaz(s, "}");
        }
        yaz(s, "],\"bookings\":[");
        for (int i = 0; i < nr; i++) {
            snprintf(b, sizeof b, "%s{\"id\":%d,\"musteri\":%d,\"oda\":%d,\"gece\":%d,\"kisi\":%d,\"ucret\":%.2f,\"giris\":",
                     i ? "," : "", r[i].id, r[i].musteri_id, r[i].oda_id,
                     r[i].gece_sayisi, r[i].kisi_sayisi, r[i].toplam_ucret);
            yaz(s, b); json_metin(s, r[i].giris_tarihi);
            yaz(s, ",\"cikis\":"); json_metin(s, r[i].cikis_tarihi);
            yaz(s, ",\"durum\":"); json_metin(s, r[i].durum); yaz(s, "}");
        }
        yaz(s, "]}");
    }
    free(o); free(m); free(r);
}

/* form govdesinden bir alan okur */
static void alan(const char *p, const char *ad, char *hedef, size_t boyut) {
    size_t n = strlen(ad), i = 0;
    hedef[0] = '\0';
    while (p && !(strncmp(p, ad, n) == 0 && p[n] == '=')) {
        p = strchr(p, '&');
        if (p) p++;
    }
    if (!p) return;
    for (p += n + 1; *p && *p != '&' && i + 1 < boyut; p++) {
        if (*p == '+') hedef[i++] = ' ';
        else if (*p == '%' && isxdigit((unsigned char)p[1]) && isxdigit((unsigned char)p[2])) {
            char h[3] = { p[1], p[2], '\0' };
            hedef[i++] = (char)strtol(h, NULL, 16);
            p += 2;
        } else hedef[i++] = *p;
    }
    hedef[i] = '\0';
}

static const char *mesaj(ServisSonuc k) {
    switch (k) {
        case SONUC_DOSYA_HATASI:       return "Kayıt yapılamadı. Lütfen tekrar deneyin.";
        case SONUC_GECERSIZ_GIRIS:     return "Girilen bilgiler eksik veya geçersiz.";
        case SONUC_ODA_NO_MEVCUT:      return "Bu oda numarası zaten kayıtlı.";
        case SONUC_ODA_BULUNAMADI:     return "Oda bulunamadı.";
        case SONUC_MUSTERI_BULUNAMADI: return "Müşteri bulunamadı.";
        case SONUC_REZ_BULUNAMADI:     return "Rezervasyon bulunamadı.";
        case SONUC_ODA_BAKIMDA:        return "Seçili oda bakımda olduğu için işlem yapılamaz.";
        case SONUC_KAPASITE_YETERSIZ:  return "Kişi sayısı oda kapasitesini aşıyor.";
        case SONUC_TARIH_GECERSIZ:     return "Tarihler geçersiz. Çıkış, girişten sonra olmalıdır.";
        case SONUC_TARIH_CAKISMA:      return "Bu oda seçilen tarihlerde dolu.";
        case SONUC_DURUM_UYGUN_DEGIL:  return "Rezervasyon bu işlem için uygun değil.";
        default:                       return "İşlem tamamlanamadı.";
    }
}

static int konaklayan_var(int oda_id) {
    int n = 0, var = 0;
    Rezervasyon *r = servis_rezervasyonlari_getir(&n, 1);
    for (int i = 0; r && i < n; i++)
        if (r[i].oda_id == oda_id && strcmp(r[i].durum, REZ_GIRIS) == 0) var = 1;
    free(r);
    return var;
}
static int kimlik_kayitli(const char *k) {
    int n = 0, var = 0;
    Musteri *m = servis_musterileri_getir(&n);
    for (int i = 0; m && i < n; i++) {
        size_t j = 0;
        while (k[j] && toupper((unsigned char)k[j]) == toupper((unsigned char)m[i].kimlik_no[j])) j++;
        if (!k[j] && !m[i].kimlik_no[j]) var = 1;
    }
    free(m);
    return var;
}

static void islem(int s, const char *yol, const char *g) {
    char a[128], b[128], c[128], d[128], e[128];
    const char *hata = NULL, *tamam = "";
    ServisSonuc k = SONUC_BASARILI;

    if (strcmp(yol, "/api/oda") == 0) {
        alan(g, "no", a, sizeof a); alan(g, "tip", b, sizeof b);
        alan(g, "kap", c, sizeof c); alan(g, "ucret", d, sizeof d);
        k = servis_oda_ekle(atoi(a), b, atoi(c), atof(d), NULL);
        tamam = "Oda eklendi.";
    } else if (strcmp(yol, "/api/musteri") == 0) {
        alan(g, "ad", a, sizeof a); alan(g, "tel", b, sizeof b); alan(g, "kimlik", c, sizeof c);
        metin_temizle(c);
        if (kimlik_kayitli(c)) hata = "Bu kimlik veya pasaport numarası zaten kayıtlı.";
        else k = servis_musteri_ekle(a, b, c, NULL);
        tamam = "Müşteri kaydedildi.";
    } else if (strcmp(yol, "/api/rez") == 0) {
        alan(g, "musteri", a, sizeof a); alan(g, "oda", b, sizeof b); alan(g, "giris", c, sizeof c);
        alan(g, "cikis", d, sizeof d); alan(g, "kisi", e, sizeof e);
        k = servis_rezervasyon_yap(atoi(a), atoi(b), c, d, atoi(e), NULL);
        tamam = "Rezervasyon oluşturuldu.";
    } else if (strcmp(yol, "/api/durum") == 0) {
        alan(g, "id", a, sizeof a); alan(g, "s", b, sizeof b);
        if (strcmp(b, ODA_DOLU) != 0 && konaklayan_var(atoi(a)))
            hata = "Bu odada konaklayan misafir var. Önce check-out yapın.";
        else k = servis_oda_durum_guncelle(atoi(a), b);
        tamam = "Oda durumu güncellendi.";
    } else if (strcmp(yol, "/api/islem") == 0) {
        alan(g, "id", a, sizeof a); alan(g, "act", b, sizeof b);
        int id = atoi(a);
        Rezervasyon r; Oda o;
        if (strcmp(b, "checkin") == 0) {
            if (servis_rezervasyon_bul(id, &r) && strcmp(r.durum, REZ_AKTIF) == 0 &&
                servis_oda_bul(r.oda_id, &o) && strcmp(o.durum, ODA_DOLU) == 0)
                hata = "Oda şu anda dolu. Önce oda boşaltılmalıdır.";
            else k = servis_check_in(id);
            tamam = "Check-in tamamlandı.";
        } else if (strcmp(b, "checkout") == 0) {
            k = servis_check_out(id); tamam = "Check-out tamamlandı.";
        } else if (strcmp(b, "cancel") == 0) {
            k = servis_rezervasyon_iptal(id); tamam = "Rezervasyon iptal edildi.";
        } else hata = "Geçersiz işlem.";
    } else hata = "Geçersiz işlem.";

    if (!hata && k != SONUC_BASARILI) hata = mesaj(k);
    baslik(s, "200 OK", "application/json");
    yaz(s, hata ? "{\"ok\":false,\"mesaj\":" : "{\"ok\":true,\"mesaj\":");
    json_metin(s, hata ? hata : tamam);
    yaz(s, "}");
}

static void sayfa(int s) {
    FILE *f = fopen("web/index.html", "rb");
    if (!f) { baslik(s, "404 Not Found", "text/plain"); yaz(s, "Panel sayfası bulunamadı."); return; }
    baslik(s, "200 OK", "text/html");
    char b[8192];
    size_t n;
    while ((n = fread(b, 1, sizeof b, f)) > 0) gonder(s, b, n);
    fclose(f);
}

static void istek(int s) {
    char b[8192], yontem[8] = "", yol[128] = "";
    size_t n = 0;
    char *govde = NULL;
    while (n + 1 < sizeof b) {
        int k = (int)recv(s, b + n, (int)(sizeof b - 1 - n), 0);
        if (k <= 0) return;
        n += (size_t)k; b[n] = '\0';
        if ((govde = strstr(b, "\r\n\r\n")) != NULL) {
            const char *u = strstr(b, "Content-Length:");
            if (!u) u = strstr(b, "content-length:");
            if (strlen(govde + 4) >= (u ? (size_t)atoi(u + 15) : 0)) break;
        }
    }
    if (!govde) return;
    /* Baska sitelerin paneli kullanmasini engelle */
    if (!strstr(b, "Host: 127.0.0.1:8080") && !strstr(b, "Host: localhost:8080")) {
        baslik(s, "403 Forbidden", "text/plain"); return;
    }
    sscanf(b, "%7s %127s", yontem, yol);
    if (strcmp(yontem, "GET") == 0 && strcmp(yol, "/") == 0) sayfa(s);
    else if (strcmp(yontem, "GET") == 0 && strcmp(yol, "/api/veri") == 0) veri_gonder(s);
    else if (strcmp(yontem, "POST") == 0 && (strstr(b, "X-Panel: 1") || strstr(b, "x-panel: 1"))) islem(s, yol, govde + 4);
    else baslik(s, "404 Not Found", "text/plain");
}

int main(void) {
#ifdef _WIN32
    WSADATA w;
    if (WSAStartup(MAKEWORD(2, 2), &w) != 0) return 1;
    DWORD sure = 1000;
#else
    signal(SIGPIPE, SIG_IGN);
    struct timeval sure = { 1, 0 };
#endif
    if (!servis_baslat()) { puts("Veri klasoru bulunamadi."); return 1; }
    int s = (int)socket(AF_INET, SOCK_STREAM, 0);
#ifndef _WIN32
    int bir = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &bir, sizeof bir);
#endif
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons(8080);
    a.sin_addr.s_addr = inet_addr("127.0.0.1");
    if (bind(s, (struct sockaddr *)&a, sizeof a) != 0 || listen(s, 16) != 0) {
        puts("8080 portu kullanilamiyor."); return 1;
    }
    puts("Panel hazir: http://localhost:8080");
    fflush(stdout);
    for (;;) {
        int c = (int)accept(s, NULL, NULL);
        if (c < 0) continue;
        setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, (const char *)&sure, sizeof sure);
        istek(c);
        KAPAT(c);
    }
}
