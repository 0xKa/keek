srpm:
	dnf -y install rpm-build rpmdevtools
	mkdir -p /tmp/keek-sources
	spectool -g -C /tmp/keek-sources "$(spec)"
	rpmbuild -bs --define "_sourcedir /tmp/keek-sources" --define "_srcrpmdir $(outdir)" "$(spec)"

.PHONY: srpm
