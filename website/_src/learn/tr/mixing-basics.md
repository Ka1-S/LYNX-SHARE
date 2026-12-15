---
source: b00f9c203e
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
## Mixer

![Her track için bir şerit bulunan Mixer](/assets/img/learn/mixing-basics-1.webp)

1. Mixer'ı `F9` ile açın. Her track'in bir şeridi vardır: ad, pan, fader, mute, solo ve ölçer.
2. Solda duran Master şeridi, duyduğunuz ve export'un yazdığı şeydir.

## Seviye ve pan

![Aşağı çekilmiş bir fader](/assets/img/learn/mixing-basics-2.webp)

1. Track'in seviyesini ayarlamak için bir fader'ı sürükleyin. Seviyeleri önce, herhangi bir efektten önce ayarlayın.
2. Fader'ın üstündeki knob track'i sola veya sağa pan eder.

Bir sesi pan ettiğinizde seviyesi de biraz değişir. LYNX SHARE'de, FL Studio'da olduğu gibi, ortaya pan edilmiş bir track normal seviyesinde (0 dB) çalar. Knob'u ne kadar çevirirseniz, çevirdiğiniz taraf o kadar yükselir; en kenarda 3 dB'ye kadar daha yüksek olur, diğer taraf ise hiçbir şeye kadar kısılır. Yani tamamen sola veya sağa pan edilmiş bir ses, ortadaki aynı sesten biraz daha yüksektir. Seviyeleri ayarlarken bunu aklınızda tutun ve bir şeyi uzağa pan ettikten sonra dengeyi yeniden kontrol edin.

Bu, FL Studio'nun `Dairesel` pan yasasıdır. Projeler bunun yerine, yüksek tarafın hiç güçlendirilmediği `Üçgen` yasasını kullanabilir. Seçim `Seçenekler › Proje ayarları (tempo, ölçü işareti)...` içinde, `Pan yasası` altındadır. FL Studio'dan gelen bir proje kendi ayarını da beraberinde getirir.

## Mute, solo ve ölçer

![Bir track'te solo](/assets/img/learn/mixing-basics-3.webp)

1. Yeşil anahtar bir track'i susturur; geri getirmek için tekrar tıklayın.
2. `S` track'i solo yapar: yalnızca onu duyarsınız. Her şeyi duymak için tekrar tıklayın.
3. Master ölçerini izleyin: en yüksek peak'leri kırmızıdan uzak tutun.

## Headroom

1. LYNX SHARE'in içinde bir iz veya Master 0 dB'nin üzerine zarar görmeden çıkabilir: miks, bir dosyanın sahip olduğundan çok daha geniş bir payla hesaplanır.
2. LYNX SHARE'den çıkan sesin bir tavanı vardır. Ses kartı ile 16 bit veya 24 bit, MP3, OGG ve M4A dışa aktarmaları tam ölçeğin üzerindeki her sample'ı tam ölçeğe keser. Master'da soft clipper yoktur, bu yüzden yüksek taşmalar sert duyulur. 32 bit float WAV onları korur.
3. Birkaç dB headroom bırakın: Master'ı zorlamak yerine fader'ları indirin ya da Master'ın sonuna bir limiter koyun.

Ayrıca bkz. [Mixer](/wiki/mixer/).
