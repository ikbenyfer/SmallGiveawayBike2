#!/bin/bash
# Robuuste apt-installatie (uit deel 1): de Ubuntu-pakketserver hangt soms midden in een download.
# Per poging een harde tijdslimiet, vastgelopen apt opruimen en dan een andere server proberen.
# Gebruik: tools/ci/apt_install.sh pakket1 pakket2 ...
APT="-o Acquire::Retries=3 -o Acquire::http::Timeout=20 -o Acquire::https::Timeout=20 -o Acquire::http::Pipeline-Depth=0"
ok=0
for m in "" http://azure.archive.ubuntu.com/ubuntu http://archive.ubuntu.com/ubuntu http://mirror.leaseweb.net/ubuntu http://ftp.halifax.rwth-aachen.de/ubuntu; do
  if [ -n "$m" ]; then
    echo "Andere server: $m"
    echo "$m" | sudo tee /etc/apt/apt-mirrors.txt > /dev/null || true
    sudo sed -i -E "s#(mirror\+file:/etc/apt/apt-mirrors.txt|https?://[^ ]*(archive|azure)[^ ]*/ubuntu/?)#$m#g" /etc/apt/sources.list.d/ubuntu.sources 2>/dev/null || true
  fi
  sudo pkill -9 -f "apt-get|/usr/lib/apt/methods" || true
  sudo rm -f /var/lib/dpkg/lock-frontend /var/lib/dpkg/lock /var/cache/apt/archives/lock /var/lib/apt/lists/lock
  sudo dpkg --configure -a || true
  if timeout -k 5 180 sudo apt-get $APT update && timeout -k 5 300 sudo apt-get $APT install -y "$@"; then ok=1; break; fi
  echo "poging mislukt of te traag"
done
[ $ok = 1 ]
