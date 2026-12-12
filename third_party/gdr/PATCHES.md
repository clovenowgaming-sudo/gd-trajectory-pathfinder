# Patch lokal pada GDR

Semua perubahan API-nya kompatibel. Format file tidak berubah untuk data yang valid.

1. **Bounds check di `importData`** (`gdr.hpp`): jumlah death/input yang tidak masuk akal
   ditolak sebelum `reserve()`. Sebelumnya file rusak bisa memicu `std::bad_alloc` dan
   menjatuhkan game.
2. **Truncated data ditolak** (`gdr.hpp`): varint yang terpotong sekarang mengembalikan
   error, sebelumnya parsing bisa berjalan tanpa henti.
3. **`peek()` aman untuk size 0** (`binarystream.hpp`): sebelumnya dereference iterator
   kosong (UB).
4. **Shift varint** (`binarystream.hpp`): shift dilakukan di `uint64_t` agar tidak overflow
   saat nilai besar.
5. **Buffer overrun di `consume(char[N])`** (`binarystream.hpp`): penulisan `result[N]`
   di luar batas dihapus.
7. **Cek jumlah input** (`gdr.hpp`): jumlah input hasil parsing harus sama dengan jumlah
   yang dideklarasikan di header. File yang terpotong tepat di batas input tadinya terbaca
   sebagai file sah dengan input berkurang diam-diam.
6. **Warning `-Wchanges-meaning`** (`gdr.hpp`): alias `OkContainer`/`ErrContainer` di
   dalam kelas `Result` dihapus dan diganti nama template lengkap.

Batasan yang TIDAK diperbaiki (dokumentasi saja): nilai `int` negatif (misalnya `seed`)
tidak bisa di-roundtrip. Mod ini hanya menulis `seed = 0`.
