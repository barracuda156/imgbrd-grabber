#ifndef SSL_CERTIFICATES_H
#define SSL_CERTIFICATES_H


// Loads the bundled Mozilla CA root certificates (from resources/certs/cacert.pem,
// refreshed periodically from https://curl.se/ca/cacert.pem) and installs them as
// Qt's default CA set. Must be called once at startup, before any HTTPS request:
// the system trust stores on old macOS targets (10.5-10.11) predate roots like
// ISRG Root X1 and would otherwise fail TLS verification against current sites.
void installBundledCaCertificates();

#endif // SSL_CERTIFICATES_H
