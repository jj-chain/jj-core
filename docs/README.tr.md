# JJ

Bu sayfa, [`README.md`](../README.md) dosyasının baş kısmının `95bedf8` commit'indeki hâlinin çevirisidir. İkisi arasında fark varsa İngilizce sayfa geçerlidir.

JJ, kendi parası olan, deneysel bir eşler arası ağdır. Parasının adı da JJ'dir. Zinciri düğümler saklar. Düğümler ayrıca küçük web sitelerini, posta kutularını, postaları ve mesajları barındırır, `.jj` adlarının nereye gittiğini de bulur. Bu depoda projenin çekirdeği bulunur: uzlaşma kuralları, düğüm, cüzdan ve uçtan uca testler.

## Durum

- **Deneysel.** Herkese açık bir ağ yok. Yazarın çalıştırdığı özel bir zincir var; bu zincir bugüne kadar yalnızca özel makinelerde çalıştı. Hem bu zincirin hem de test ağının paraları, değeri olmayan test paralarıdır. Bir ana ağ kurulursa, önceden duyurulacak kendi ilk bloğuyla başlar ve önceki zincirlerden ona hiçbir şey aktarılmaz. Ana ağın başlangıcında blokları kesinleştiren üyeler, yazarın çalıştırdığı düğümlerdir. Yani o dönemde bir bloğun kesinleşmesi, yazarın düğümlerinin o bloğa oy verdiği anlamına gelir. Üyelik kurala bağlıdır: iyi hizmet veren ve ağ teminat istemeye başladığında bu teminatı yatıran her düğüm, kim çalıştırırsa çalıştırsın, üye olur ([`THREAT_MODEL.md`](../THREAT_MODEL.md), "Finality v2").
- Herkese açık bir test ağı hazırlanıyor: [`docs/TESTNET.md`](TESTNET.md). Bu ağ henüz çalışmıyor.
- Bir sonraki sürümde biçim bir kez değişecek. Bu değişiklikle, başka yeniliklerin yanında, kuantum bilgisayarlara dayanacak şekilde tasarlanmış imzalara geçilecek. Tasarımı burada, ama henüz koda dökülmedi: [`docs/NEXT-NETWORK.md`](NEXT-NETWORK.md).
- Kod, 64 bit Windows ve Linux'ta (x86-64) ve 64 bit ARM Linux'ta çalışır.
- Verilerdeki bazı alanların adları Türkçedir. Çünkü proje Türkçe başladı ve mevcut veriler bu adlarla imzalandı. Bu adların hepsi, anlamlarıyla birlikte [`src/wire.rs`](../src/wire.rs) ve [`PROTOCOL.md`](../PROTOCOL.md) dosyalarında listelenir. Geri kalan her şey İngilizcedir.
- [`docs/SPECIFICATION.md`](SPECIFICATION.md): zincirin kuralları. İkinci bir uygulama yazmaya yetecek kadar eksiksizdir; test vektörleri [`tests/vectors/spec`](../tests/vectors/spec) klasöründedir. Başlangıç noktası ve adların listesi [`PROTOCOL.md`](../PROTOCOL.md) dosyasıdır.
- [`THREAT_MODEL.md`](../THREAT_MODEL.md): JJ'nin neyi kime karşı koruduğu, neyi korumadığı ve kabul edilen riskler.
- [`SECURITY.md`](../SECURITY.md): bir güvenlik açığının gizli olarak nasıl bildirileceği.
- [`CONTRIBUTING.md`](../CONTRIBUTING.md): katkıda bulunanlar için derleme, test ve projedeki çalışma alışkanlıkları.
