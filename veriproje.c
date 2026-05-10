#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define KULLANICI_DOSYASI "kullanicilar.txt"
#define MAX_KA  30
#define MAX_SFR 30
#define MAX_SEM 10
#define MAX_AD  50
#define MAX_TIP 10
#define MAX_LOG 200
#define HASH_BOYUT 53

/* Programda kullandigim temel yapilar */

typedef struct Kullanici {
    char k_adi[MAX_KA];
    char sifre[MAX_SFR];
    struct Kullanici* sonraki;
} Kullanici;

/* Hisseleri agacta tutmak icin */
typedef struct Hisse {
    char sembol[MAX_SEM];
    char sirketAdi[MAX_AD];
    float fiyat;
    int aktif;
    int yukseklik;
    struct Hisse *sol, *sag;
} Hisse;

/* Al sat emirleri burada tutuluyor */
typedef struct Emir {
    int   id;
    char  tip[MAX_TIP];
    char  sembol[MAX_SEM];
    float hedefFiyat;
    int   oncelik;
    struct Emir* sonraki;
} Emir;

/* Islem gecmisi icin stack dugumu */
typedef struct Islem {
    char kayit[MAX_LOG];
    struct Islem* alt;
} Islem;

typedef struct HashNode {
    char sembol[MAX_SEM];
    Hisse* hisse;
    struct HashNode* sonraki;
} HashNode;

typedef struct Bildirim {
    char metin[MAX_LOG];
    struct Bildirim* sonraki;
} Bildirim;

/* Programin genelinde kullanilan degiskenler */
static Kullanici* kullaniciListesi = NULL;
static Kullanici* girisYapan      = NULL;
static Islem*     gecmisUst       = NULL;
static Emir*      emirKuyrugu     = NULL;
static HashNode*  sembolIndex[HASH_BOYUT] = {0};
static Bildirim*  bildirimBas     = NULL;
static Bildirim*  bildirimSon     = NULL;
static int        emirSayaci      = 5000;

/* Klavyeden yazilani daha duzgun almak icin */
static void guvenliOku(char* tampon, int boyut) {
    (void)boyut;  /* boyut simdilik format icinde ayarli */
    if (scanf("%29s", tampon) != 1)
        tampon[0] = '\0';
}

/* Kullanici bilgilerini dosyaya yazma ve okuma bolumu */

static void kullanicilariKaydet(void) {
    FILE* fp = fopen(KULLANICI_DOSYASI, "w");
    if (!fp) { perror("Dosya acilamadi"); return; }
    for (Kullanici* t = kullaniciListesi; t; t = t->sonraki)
        fprintf(fp, "%s %s\n", t->k_adi, t->sifre);
    fclose(fp);
}

static void kullanicilariYukle(void) {
    FILE* fp = fopen(KULLANICI_DOSYASI, "r");
    if (!fp) return;
    char ka[MAX_KA], s[MAX_SFR];
    while (fscanf(fp, "%29s %29s", ka, s) == 2) {
        Kullanici* yeni = (Kullanici*)malloc(sizeof(Kullanici));
        if (!yeni) { perror("malloc"); break; }
        strncpy(yeni->k_adi, ka, MAX_KA - 1); yeni->k_adi[MAX_KA-1] = '\0';
        strncpy(yeni->sifre,  s,  MAX_SFR - 1); yeni->sifre[MAX_SFR-1] = '\0';
        yeni->sonraki    = kullaniciListesi;
        kullaniciListesi = yeni;
    }
    fclose(fp);
}

/* Bu kullanici adi daha once alinmis mi diye bakiyor */
static int kullaniciVarMi(const char* ka) {
    for (Kullanici* t = kullaniciListesi; t; t = t->sonraki)
        if (strcmp(t->k_adi, ka) == 0) return 1;
    return 0;
}

static void kullaniciKayit(void) {
    char ka[MAX_KA], s[MAX_SFR];
    printf("\n--- YENI KAYIT ---\n");
    printf("Kullanici Adi: "); guvenliOku(ka, MAX_KA);

    if (kullaniciVarMi(ka)) {
        printf("Bu kullanici adi zaten alinmis!\n");
        return;
    }

    printf("Sifre: "); guvenliOku(s, MAX_SFR);

    Kullanici* yeni = (Kullanici*)malloc(sizeof(Kullanici));
    if (!yeni) { perror("malloc"); return; }
    strncpy(yeni->k_adi, ka, MAX_KA - 1); yeni->k_adi[MAX_KA-1] = '\0';
    strncpy(yeni->sifre,  s,  MAX_SFR - 1); yeni->sifre[MAX_SFR-1] = '\0';
    yeni->sonraki    = kullaniciListesi;
    kullaniciListesi = yeni;

    kullanicilariKaydet();
    printf("Kayit basarili!\n");
}

static int kullaniciGiris(void) {
    char ka[MAX_KA], s[MAX_SFR];
    printf("\n--- GIRIS YAP ---\n");
    printf("Kullanici Adi: "); guvenliOku(ka, MAX_KA);
    printf("Sifre: ");         guvenliOku(s,  MAX_SFR);

    for (Kullanici* t = kullaniciListesi; t; t = t->sonraki) {
        if (strcmp(t->k_adi, ka) == 0 && strcmp(t->sifre, s) == 0) {
            girisYapan = t;
            return 1;
        }
    }
    return 0;
}

/* Hisseleri dengeli agacta tutan kisim */

static int avlYukseklik(const Hisse* n) { return n ? n->yukseklik : 0; }
static int avlMax(int a, int b)          { return a > b ? a : b; }
static int avlDenge(const Hisse* n)      { return n ? avlYukseklik(n->sol) - avlYukseklik(n->sag) : 0; }

static unsigned hashAl(const char* s) {
    unsigned h = 0;
    while (*s) h = (h * 31u + (unsigned char)*s++) % HASH_BOYUT;
    return h;
}

static void indexEkle(Hisse* h) {
    unsigned k;
    HashNode* n;
    if (!h) return;
    k = hashAl(h->sembol);
    for (n = sembolIndex[k]; n; n = n->sonraki)
        if (strcmp(n->sembol, h->sembol) == 0) { n->hisse = h; return; }
    n = (HashNode*)malloc(sizeof(HashNode));
    if (!n) { perror("malloc"); return; }
    strncpy(n->sembol, h->sembol, MAX_SEM - 1); n->sembol[MAX_SEM-1] = '\0';
    n->hisse = h;
    n->sonraki = sembolIndex[k];
    sembolIndex[k] = n;
}

static Hisse* indexBul(const char* sembol) {
    HashNode* n;
    for (n = sembolIndex[hashAl(sembol)]; n; n = n->sonraki)
        if (strcmp(n->sembol, sembol) == 0 && n->hisse->aktif) return n->hisse;
    return NULL;
}

static void indexSil(const char* sembol) {
    unsigned k = hashAl(sembol);
    HashNode *n = sembolIndex[k], *onceki = NULL;
    while (n) {
        if (strcmp(n->sembol, sembol) == 0) {
            if (onceki) onceki->sonraki = n->sonraki;
            else sembolIndex[k] = n->sonraki;
            free(n);
            return;
        }
        onceki = n; n = n->sonraki;
    }
}

static void yukseklikGuncelle(Hisse* n) {
    if (n)
        n->yukseklik = 1 + avlMax(avlYukseklik(n->sol), avlYukseklik(n->sag));
}

static Hisse* sagDondur(Hisse* y) {
    Hisse* x  = y->sol;
    Hisse* T2 = x->sag;
    x->sag = y;
    y->sol = T2;
    yukseklikGuncelle(y);
    yukseklikGuncelle(x);
    return x;
}

static Hisse* solDondur(Hisse* x) {
    Hisse* y  = x->sag;
    Hisse* T2 = y->sol;
    y->sol = x;
    x->sag = T2;
    yukseklikGuncelle(x);
    yukseklikGuncelle(y);
    return y;
}

static Hisse* hisseEkle(Hisse* node, const char* sembol,
                         const char* ad, float fiyat) {
    /* Once normal agac ekleme yapiliyor */
    if (!node) {
        Hisse* yeni = (Hisse*)malloc(sizeof(Hisse));
        if (!yeni) { perror("malloc"); return NULL; }
        strncpy(yeni->sembol,    sembol, MAX_SEM - 1); yeni->sembol[MAX_SEM-1]   = '\0';
        strncpy(yeni->sirketAdi, ad,     MAX_AD  - 1); yeni->sirketAdi[MAX_AD-1] = '\0';
        yeni->fiyat     = fiyat;
        yeni->aktif     = 1;
        yeni->sol = yeni->sag = NULL;
        yeni->yukseklik = 1;
        return yeni;
    }

    int cmp = strcmp(sembol, node->sembol);
    if      (cmp < 0) node->sol = hisseEkle(node->sol, sembol, ad, fiyat);
    else if (cmp > 0) node->sag = hisseEkle(node->sag, sembol, ad, fiyat);
    else {
        strncpy(node->sirketAdi, ad, MAX_AD - 1); node->sirketAdi[MAX_AD-1] = '\0';
        node->fiyat = fiyat;
        node->aktif = 1;
        return node;
    }

    /* Sonra yukseklik bilgisi yenileniyor */
    yukseklikGuncelle(node);

    /* Agac fazla yamuldu mu diye kontrol */
    int d = avlDenge(node);

    /* Sol sol durumu */
    if (d > 1 && strcmp(sembol, node->sol->sembol) < 0)
        return sagDondur(node);
    /* Sag sag durumu */
    if (d < -1 && strcmp(sembol, node->sag->sembol) > 0)
        return solDondur(node);
    /* Sol sag durumu */
    if (d > 1 && strcmp(sembol, node->sol->sembol) > 0) {
        node->sol = solDondur(node->sol);
        return sagDondur(node);
    }
    /* Sag sol durumu */
    if (d < -1 && strcmp(sembol, node->sag->sembol) < 0) {
        node->sag = sagDondur(node->sag);
        return solDondur(node);
    }
    return node;
}

/* Hisseyi sembolune gore ariyor */
static Hisse* hisseBul(Hisse* node, const char* sembol) {
    if (!node) return NULL;
    int cmp = strcmp(sembol, node->sembol);
    if (cmp == 0)  return node->aktif ? node : NULL;
    if (cmp  < 0)  return hisseBul(node->sol, sembol);
    return hisseBul(node->sag, sembol);
}

/* Yapilan islemleri gecmise ekleme bolumu */

static void logEkle(const char* kullanici, const char* tip,
                    const char* sembol, float fiyat) {
    Islem* yeni = (Islem*)malloc(sizeof(Islem));
    if (!yeni) { perror("malloc"); return; }

    time_t now = time(NULL);
    struct tm* t = localtime(&now);
    snprintf(yeni->kayit, MAX_LOG,
             "[%02d:%02d:%02d] %s | %s %s @ %.2f TL",
             t->tm_hour, t->tm_min, t->tm_sec,
             kullanici, tip, sembol, fiyat);

    yeni->alt  = gecmisUst;
    gecmisUst  = yeni;
}

static void hisseKaydet(Hisse** kok, const char* sembol, const char* ad, float fiyat) {
    *kok = hisseEkle(*kok, sembol, ad, fiyat);
    indexEkle(hisseBul(*kok, sembol));
}

static int hisseSil(Hisse* kok, const char* sembol) {
    Hisse* h = hisseBul(kok, sembol);
    if (!h) return 0;
    h->aktif = 0;
    indexSil(sembol);
    return 1;
}

static void avlTemizle(Hisse* node);

static void bildirimEkle(const char* metin) {
    Bildirim* yeni = (Bildirim*)malloc(sizeof(Bildirim));
    if (!yeni) { perror("malloc"); return; }
    strncpy(yeni->metin, metin, MAX_LOG - 1); yeni->metin[MAX_LOG-1] = '\0';
    yeni->sonraki = NULL;
    if (!bildirimSon) bildirimBas = bildirimSon = yeni;
    else { bildirimSon->sonraki = yeni; bildirimSon = yeni; }
}

static void bildirimleriYazdir(void) {
    if (!bildirimBas) { printf("  Kuyrukta bildirim yok.\n"); return; }
    while (bildirimBas) {
        Bildirim* sil = bildirimBas;
        printf("  %s\n", sil->metin);
        bildirimBas = bildirimBas->sonraki;
        free(sil);
    }
    bildirimSon = NULL;
}

/* Emir verme ve oncelige gore siralama kismi */

static void emirVer(const char* tip, const char* sembol,
                    float fiyat, int oncelik) {
    Emir* yeni = (Emir*)malloc(sizeof(Emir));
    if (!yeni) { perror("malloc"); return; }

    yeni->id = ++emirSayaci;
    strncpy(yeni->tip,    tip,    MAX_TIP - 1); yeni->tip[MAX_TIP-1]   = '\0';
    strncpy(yeni->sembol, sembol, MAX_SEM - 1); yeni->sembol[MAX_SEM-1] = '\0';
    yeni->hedefFiyat = fiyat;
    yeni->oncelik    = oncelik;
    yeni->sonraki    = NULL;

    /* Onceligi buyuk olan daha uste geliyor */
    if (!emirKuyrugu || emirKuyrugu->oncelik < oncelik) {
        yeni->sonraki = emirKuyrugu;
        emirKuyrugu   = yeni;
    } else {
        Emir* temp = emirKuyrugu;
        while (temp->sonraki && temp->sonraki->oncelik >= oncelik)
            temp = temp->sonraki;
        yeni->sonraki  = temp->sonraki;
        temp->sonraki  = yeni;
    }

    logEkle(girisYapan->k_adi, tip, sembol, fiyat);
    {
        char mesaj[MAX_LOG];
        snprintf(mesaj, MAX_LOG, "FIFO kuyruk: %s icin %s emri sisteme girdi.", sembol, tip);
        bildirimEkle(mesaj);
    }
    printf("Emir alindi. ID: %d\n", yeni->id);
}

/* Ekrana liste ve tablo yazdiran fonksiyonlar */

static void borsaYazdir(const Hisse* kok) {
    if (!kok) return;
    borsaYazdir(kok->sol);
    if (kok->aktif)
        printf("  %-10s | %-25s | %8.2f TL\n",
               kok->sembol, kok->sirketAdi, kok->fiyat);
    borsaYazdir(kok->sag);
}

static int diziyeAktar(const Hisse* kok, Hisse** dizi, int n) {
    if (!kok) return n;
    n = diziyeAktar(kok->sol, dizi, n);
    if (kok->aktif) dizi[n++] = (Hisse*)kok;
    return diziyeAktar(kok->sag, dizi, n);
}

static Hisse* diziAra(Hisse** dizi, int n, const char* sembol) {
    int i;
    for (i = 0; i < n; i++)
        if (strcmp(dizi[i]->sembol, sembol) == 0) return dizi[i];
    return NULL;
}

static void performansTesti(void) {
    int boyutlar[] = {100, 1000, 3000};
    int b, i, tekrar = 500;
    printf("\n  Veri      Dizi(ms)   AVL(ms)\n");
    printf("  ----------------------------\n");
    for (b = 0; b < 3; b++) {
        int n = boyutlar[b];
        Hisse* kok = NULL;
        Hisse** dizi = (Hisse**)malloc(sizeof(Hisse*) * n);
        char sembol[MAX_SEM], ad[MAX_AD];
        clock_t t1, t2;
        double diziMs, avlMs;
        if (!dizi) { perror("malloc"); return; }
        for (i = 0; i < n; i++) {
            sprintf(sembol, "H%04d", i);
            sprintf(ad, "Sirket%d", i);
            kok = hisseEkle(kok, sembol, ad, (float)i);
        }
        diziyeAktar(kok, dizi, 0);
        sprintf(sembol, "H%04d", n - 1);
        t1 = clock();
        for (i = 0; i < tekrar; i++) (void)diziAra(dizi, n, sembol);
        t2 = clock();
        diziMs = 1000.0 * (t2 - t1) / CLOCKS_PER_SEC;
        t1 = clock();
        for (i = 0; i < tekrar; i++) (void)hisseBul(kok, sembol);
        t2 = clock();
        avlMs = 1000.0 * (t2 - t1) / CLOCKS_PER_SEC;
        printf("  %-8d %8.3f %8.3f\n", n, diziMs, avlMs);
        free(dizi);
        avlTemizle(kok);
    }
}


static void emirleriYazdir(void) {
    if (!emirKuyrugu) { printf("  Bekleyen emir yok.\n"); return; }
    printf("  %-6s %-8s %-10s %-10s %s\n",
           "ID", "Tip", "Sembol", "Fiyat", "Oncelik");
    printf("  %s\n", "----------------------------------------------");
    for (Emir* e = emirKuyrugu; e; e = e->sonraki)
        printf("  %-6d %-8s %-10s %-10.2f %d\n",
               e->id, e->tip, e->sembol, e->hedefFiyat, e->oncelik);
}

static void gecmisYazdir(void) {
    if (!gecmisUst) { printf("  Gecmis islem yok.\n"); return; }
    for (Islem* i = gecmisUst; i; i = i->alt)
        printf("  %s\n", i->kayit);
}

/* Program kapanirken ayrilan yerleri bosaltiyoruz */

static void avlTemizle(Hisse* node) {
    if (!node) return;
    avlTemizle(node->sol);
    avlTemizle(node->sag);
    free(node);
}

static void kullanicilariTemizle(void) {
    Kullanici* t;
    while (kullaniciListesi) { t = kullaniciListesi->sonraki; free(kullaniciListesi); kullaniciListesi = t; }
}

static void emirleriTemizle(void) {
    Emir* e;
    while (emirKuyrugu) { e = emirKuyrugu->sonraki; free(emirKuyrugu); emirKuyrugu = e; }
}

static void gecmisiTemizle(void) {
    Islem* i;
    while (gecmisUst) { i = gecmisUst->alt; free(gecmisUst); gecmisUst = i; }
}

static void indexTemizle(void) {
    int i;
    for (i = 0; i < HASH_BOYUT; i++) {
        HashNode* n = sembolIndex[i];
        while (n) {
            HashNode* sil = n;
            n = n->sonraki;
            free(sil);
        }
        sembolIndex[i] = NULL;
    }
}

static void bildirimleriTemizle(void) {
    while (bildirimBas) {
        Bildirim* sil = bildirimBas;
        bildirimBas = bildirimBas->sonraki;
        free(sil);
    }
    bildirimSon = NULL;
}

/* Programin basladigi asil yer */

int main(void) {
    kullanicilariYukle();

    /* Program acilinca hazir gelen birkac hisse */
    Hisse* borsa = NULL;
    hisseKaydet(&borsa, "ASELS", "Aselsan",           64.20f);
    hisseKaydet(&borsa, "THYAO", "Turk Hava Yollari",285.00f);
    hisseKaydet(&borsa, "EREGL", "Eregli Demir Celik",37.50f);
    hisseKaydet(&borsa, "BIMAS", "BIM Magazalar",    440.00f);
    hisseKaydet(&borsa, "SISE",  "Sisecam",           35.80f);

    int secim;

    for (;;) {
        if (!girisYapan) {
            printf("\n==============================\n");
            printf("  Borsa - Hosgeldiniz\n");
            printf("==============================\n");
            printf("  1. Kayit Ol\n  2. Giris Yap\n  3. Cikis\n");
            printf("Secim: ");
            if (scanf("%d", &secim) != 1) { while(getchar()!='\n'); continue; }

            if      (secim == 1) kullaniciKayit();
            else if (secim == 2) {
                if (kullaniciGiris()) printf("\nHosgeldin, %s!\n", girisYapan->k_adi);
                else                 printf("\nHatali kullanici adi veya sifre!\n");
            }
            else break;

        } else {
            printf("\n==============================\n");
            printf("  Panel: %s\n", girisYapan->k_adi);
            printf("==============================\n");
            printf("  1. Piyasayi Izle\n");
            printf("  2. Emir Ver\n");
            printf("  3. Emirleri Gor\n");
            printf("  4. Islem Gecmisi\n");
            printf("  5. Hisse Sorgula\n");
            printf("  6. Hisse Ekle/Guncelle\n");
            printf("  7. Hisse Sil\n");
            printf("  8. FIFO Bildirim Kuyrugu\n");
            printf("  9. Performans Testi\n");
            printf("  10. Oturumu Kapat\n");
            printf("Secim: ");
            if (scanf("%d", &secim) != 1) { while(getchar()!='\n'); continue; }

            switch (secim) {
            case 1:
                printf("\n  %-10s | %-25s | %s\n", "Sembol", "Sirket", "Fiyat");
                printf("  %s\n", "-----------------------------------------------");
                borsaYazdir(borsa);
                break;

            case 2: {
                char s[MAX_SEM], t[MAX_TIP];
                float f; int o;
                printf("Sembol    : "); guvenliOku(s, MAX_SEM);
                printf("Tip (AL/SAT): "); guvenliOku(t, MAX_TIP);
                printf("Fiyat     : ");
                if (scanf("%f", &f) != 1) { printf("Gecersiz fiyat.\n"); break; }
                printf("Oncelik   : ");
                if (scanf("%d", &o) != 1) { printf("Gecersiz oncelik.\n"); break; }
                emirVer(t, s, f, o);
                break;
            }

            case 3:
                printf("\n--- Bekleyen Emirler ---\n");
                emirleriYazdir();
                break;

            case 4:
                printf("\n--- Islem Gecmisi ---\n");
                gecmisYazdir();
                break;

            case 5: {
                char s[MAX_SEM];
                printf("Sorgulanacak sembol: "); guvenliOku(s, MAX_SEM);
                Hisse* h = indexBul(s);
                if (h) printf("  %s (%s): %.2f TL\n", h->sembol, h->sirketAdi, h->fiyat);
                else   printf("  Hisse bulunamadi: %s\n", s);
                break;
            }

            case 6: {
                char s[MAX_SEM], ad[MAX_AD];
                float f;
                printf("Sembol    : "); guvenliOku(s, MAX_SEM);
                printf("Sirket adi: "); guvenliOku(ad, MAX_AD);
                printf("Fiyat     : ");
                if (scanf("%f", &f) != 1) { printf("Gecersiz fiyat.\n"); break; }
                hisseKaydet(&borsa, s, ad, f);
                printf("Hisse kaydedildi/guncellendi.\n");
                break;
            }

            case 7: {
                char s[MAX_SEM];
                printf("Silinecek sembol: "); guvenliOku(s, MAX_SEM);
                if (hisseSil(borsa, s)) printf("Hisse silindi.\n");
                else printf("Hisse bulunamadi.\n");
                break;
            }

            case 8:
                printf("\n--- FIFO Bildirim Kuyrugu ---\n");
                bildirimleriYazdir();
                break;

            case 9:
                performansTesti();
                break;

            case 10:
                printf("Oturum kapatildi.\n");
                girisYapan = NULL;
                break;

            default:
                printf("Gecersiz secim.\n");
            }
        }
    }

    /* Cikarken bellegi temizle */
    avlTemizle(borsa);
    kullanicilariTemizle();
    emirleriTemizle();
    gecmisiTemizle();
    indexTemizle();
    bildirimleriTemizle();

    printf("Gorusuruz!\n");
    return 0;
}
