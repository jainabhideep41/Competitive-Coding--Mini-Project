@echo off
powershell -NoProfile -Command ^
  "$q = '[out:xml][timeout:30];(way[\"highway\"](28.627,77.208,28.645,77.228);node[\"name\"](28.627,77.208,28.645,77.228););(._;^>;);out body qt;';" ^
  "$url = 'https://overpass-api.de/api/interpreter';" ^
  "Invoke-WebRequest -Uri $url -Method POST -Body @{data=$q} -OutFile 'data\map_test.osm';"
