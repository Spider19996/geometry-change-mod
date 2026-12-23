.PHONY: *

VERSION = $(shell sed -n 's/.*"Version": "\([^"]*\)".*/\1/p' ./package/metadata.json)

install:
	kpackagetool6 --type=KWin/Effect -i ./package || kpackagetool6 --type=KWin/Effect -u ./package

uninstall:
	kpackagetool6 --type=KWin/Effect -r kwin4_effect_geometry_change_krohnkite

package:
	tar -czf ./kwin4_effect_geometry_change_krohnkite_${subst .,_,${VERSION}}.tar.gz ./package --transform s/package/kwin4_effect_geometry_change_krohnkite/
