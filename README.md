# libreshop-client

Wii Homebrew downloader. Powered by Open Shop Channel

### Build instructions
Before building, install these dependencies:
```
pacman -S ppc-zip ppc-jansson
```
You need to install wii-curl from https://github.com/AndrewPiroli/wii-curl

```
./data/create_acknowledgements
make
cp libreshop-client.dol libreshop/boot.dol
cp data/default_config.json libreshop/config.json
zip -r libreshop.zip libreshop/
```
