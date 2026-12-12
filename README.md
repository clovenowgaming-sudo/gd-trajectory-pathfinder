# Trajectory & Pathfinder (Geode mod)

Mod untuk Geometry Dash **2.2091** dan Geode **6.1.0**. Isinya:

- **Trajectory**: preview lintasan cube dari posisi sekarang. Digambar sebagai satu `CCDrawNode`
  yang di-redraw tiap N frame.
- **Pathfinder**: mencari jadwal klik yang bisa lolos dari spike dan blok di depan.
  Pencarian jalan sedikit demi sedikit per frame dengan budget waktu adaptif.
- **Macro**: rekam dan putar input dalam format **GDR2** (`gdr::Replay`). Death ikut
  tersimpan sebagai death frame, jadi file macro tahu di mana setiap attempt mati.
- **Tombol `TJ` di pause menu**: nyala/mati seluruh fitur. Tombol `MENU` membuka panel tab
  Trajectory | Pathfinder | Macro.

## Cara pakai

1. Buka level, lalu pause. Di kanan layar ada tombol `TJ ON/OFF` dan `MENU`.
2. `MENU` → tab **Trajectory**: atur on/off, kecepatan, interval redraw, panjang preview.
3. Tab **Pathfinder**: on/off dan budget CPU per frame.
4. Tab **Macro**: aktifkan *Rekam macro*. Saat level selesai atau keluar, macro disimpan ke
   `save/macro_<levelId>.gdr2`. Tombol *Putar macro level ini* memutar file itu saat level
   dibuka ulang.

## Untuk HP kentang

Default sudah dibuat ringan: redraw tiap 4 frame, preview 1.2 detik, budget 0.4 ms/frame.
Kalau masih berat, di tab Trajectory pilih *Redraw* 8 frame dan *Preview* 0.8 s, dan di tab
Pathfinder pilih budget 0.2 ms.

## Cara build

Build di GitHub Actions lewat `.github/workflows/build.yml`. Build lokal:

```
export GEODE_SDK=/path/ke/geode-6.1.0
cmake -B build -S . && cmake --build build
```

## Test di sandbox (tanpa Geode)

- `bash tests/run_smoke.sh`: menguji core (fisika, pathfinder, budget, macro GDR, file rusak,
  perf). Dijalankan juga di CI sebelum build.
- `bash tests/check_glue.sh`: cek sintaks lapisan Geode terhadap stub di `tests/geode_stubs`.

## Status verifikasi (jujur)

Sudah diuji: logika fisika (apex lompatan, spike, blok, dinding), pathfinder (menemukan jalur
dan jalurnya benar-benar aman saat disimulasikan ulang, menolak jalur mustahil), budget
resumable, roundtrip GDR termasuk death, file macro terpotong ditolak tanpa crash, dan
ASan/UBSan bersih. Mutation test: mematikan logika spike membuat 3 test gagal.

**Belum diuji:**
- Build terhadap Geode SDK 6.1.0 dan header GD 2.2091 asli.
- Akurasi arc terhadap game. Konstanta di `physics.hpp` adalah estimasi. Kalau arc preview
  beda dengan arc asli, sesuaikan `gravity`, `jumpVel`, dan `speedX`.
- Klasifikasi solid/hazard. Mod memakai `GameObject::m_objectType`. Titik ini ditandai
  `VERIFY` di `src/mod/main.cpp`.
- Frame timing. Tick diambil dari `m_gameState.m_currentProgress` (240 tps). Replay bisa
  meleset kalau game memakai tick yang berbeda.

## Lisensi dan sumber kode

- GDR (`third_party/gdr`) divendor dari GDReplayFormat (commit tercatat di `SOURCE.md`),
  dengan patch yang didokumentasikan di `PATCHES.md`.
- Kode zBot **tidak** disalin ke repo ini. Lisensi zBot hanya mengizinkan pemakaian pribadi
  dan melarang distribusi. Macro di mod ini memakai format GDR yang sama dengan zBot, jadi
  file macro bisa dipertukarkan secara format.
