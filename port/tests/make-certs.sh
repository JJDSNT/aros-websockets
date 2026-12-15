#!/bin/sh
# make-certs.sh DIR - throwaway test PKI: a CA, and a server certificate for
# DNS name peer.test signed by it (EC P-256, 2 days). Never reuse elsewhere.
set -eu
d=$1
openssl ecparam -name prime256v1 -genkey -noout -out "$d/server.key"
openssl req -new -key "$d/server.key" -subj "/CN=peer.test" -out "$d/server.csr"
# Validity starts a day back: the AROS hosted clock runs on the host's local
# time as if it were UTC (AROS-TIME-1), so a certificate valid from "now" is
# in the future for AROS west of UTC.
start=$(date -u -d '-1 day' +%Y%m%d%H%M%SZ)
end=$(date -u -d '+2 days' +%Y%m%d%H%M%SZ)
mkdir -p "$d/ca-db"
: > "$d/ca-db/index"
cat > "$d/ca.cnf" <<CNF
[ca]
default_ca = test
[test]
database = $d/ca-db/index
new_certs_dir = $d/ca-db
serial = $d/ca-db/serial
default_md = sha256
policy = any
copy_extensions = none
unique_subject = no
[any]
commonName = supplied
[ca_ext]
basicConstraints = critical,CA:TRUE
keyUsage = critical,keyCertSign,cRLSign
[server]
subjectAltName = DNS:peer.test
basicConstraints = CA:FALSE
keyUsage = digitalSignature
extendedKeyUsage = serverAuth
CNF
echo 01 > "$d/ca-db/serial"
openssl ecparam -name prime256v1 -genkey -noout -out "$d/ca.key"
openssl req -new -key "$d/ca.key" -subj "/CN=aros-websockets test CA" -out "$d/ca.csr"
openssl ca -batch -selfsign -config "$d/ca.cnf" -keyfile "$d/ca.key" \
	-startdate "$start" -enddate "$end" -extensions ca_ext -notext \
	-in "$d/ca.csr" -out "$d/ca.pem" 2>/dev/null
openssl ca -batch -config "$d/ca.cnf" -cert "$d/ca.pem" -keyfile "$d/ca.key" \
	-startdate "$start" -enddate "$end" -extensions server -notext \
	-in "$d/server.csr" -out "$d/server.pem" 2>/dev/null
# a second, unrelated CA for the negative check
openssl ecparam -name prime256v1 -genkey -noout -out "$d/other.key"
openssl req -x509 -new -key "$d/other.key" -sha256 -days 2 -subj "/CN=unrelated CA" -out "$d/other.pem"
