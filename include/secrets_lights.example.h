/**
 * @file secrets_lights.example.h
 * @brief Template for secrets_lights.h (board 2, lights and entrance), without real values.
 *
 * Copy this file to include/secrets_lights.h and fill in the values. secrets_lights.h
 * is excluded by .gitignore: never commit credentials, certificates or keys.
 * The certificate and key are the ones created for Thing smartloft-<code>-lights
 * (folder certificados-lights/, kept outside the repository).
 */
#pragma once

namespace secrets {

// The WiFi network is not compiled in: it is chosen in the captive portal.
// WPA2 password of the portal access point (8 to 63 characters).
constexpr char PORTAL_PASSWORD[] = "YOUR_PORTAL_PASSWORD";

// AWS IoT -> Connect -> Domain configurations -> iot:Data-ATS domain name.
constexpr char AWS_IOT_ENDPOINT[] = "xxxxxxxx-ats.iot.us-east-2.amazonaws.com";

// Contents of AmazonRootCA1.pem.
constexpr char ROOT_CA[] = R"PEM(-----BEGIN CERTIFICATE-----
PASTE_ROOT_CA_HERE
-----END CERTIFICATE-----
)PEM";

// Contents of the ...-certificate.pem.crt file.
constexpr char DEVICE_CERTIFICATE[] = R"PEM(-----BEGIN CERTIFICATE-----
PASTE_DEVICE_CERTIFICATE_HERE
-----END CERTIFICATE-----
)PEM";

// Contents of the ...-private.pem.key file.
constexpr char DEVICE_PRIVATE_KEY[] = R"PEM(-----BEGIN RSA PRIVATE KEY-----
PASTE_PRIVATE_KEY_HERE
-----END RSA PRIVATE KEY-----
)PEM";

}  // namespace secrets
