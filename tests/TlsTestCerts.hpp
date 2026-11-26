// tests/TlsTestCerts.hpp
// Test-only self-signed certificate (CN=localhost, SAN DNS:localhost + IP:127.0.0.1).
// Generated with:
//   openssl req -x509 -newkey rsa:2048 -nodes -keyout key.pem -out cert.pem \
//     -days 3650 -subj "/CN=localhost" \
//     -addext "subjectAltName=DNS:localhost,IP:127.0.0.1"
// The key is a throwaway fixture; it MUST NOT be used outside the test suite.

#pragma once

namespace MyProt { namespace TestTls {

inline const char* CertPem() {
    return
"-----BEGIN CERTIFICATE-----\n"
"MIIDJTCCAg2gAwIBAgIUZtQElLyPZfFkHhxEA6P6pnLSEOswDQYJKoZIhvcNAQEL\n"
"BQAwFDESMBAGA1UEAwwJbG9jYWxob3N0MB4XDTI2MTExMDAxNDQxOVoXDTM2MTEw\n"
"NzAxNDQxOVowFDESMBAGA1UEAwwJbG9jYWxob3N0MIIBIjANBgkqhkiG9w0BAQEF\n"
"AAOCAQ8AMIIBCgKCAQEA46KeR8+Fc3uhFkb9ZFSfVEtei9SH0nPdpvSmf8bgRF8u\n"
"DupfhkGqg1gavW1YmE6A+DkM1n+Mq8TJ9nytB/C0bMfoLYfeUk9CXfK+4O+d67eX\n"
"9tF9qnCbf/Dk5Ti/hHr1oe2Y8KYaTo+jSY3WU6tNNgBTGJLOMJWi/WlYl5D+oYWN\n"
"KN82aYtgA/S1TlpJvFNAb0Jjz63pDtU+34SVpUNrEitLmdUwr0jkUcxTSf1G2OoQ\n"
"X+w7rrJL3uejPN4eqmzPC4Y0P4eG4OWwj07azAkFGv+I62Z9AXucM2QH/RpkASpo\n"
"mnOPKaSJ0z5Zeup+iQbJwGu9vo5IcsMSCMPxHtm4uQIDAQABo28wbTAdBgNVHQ4E\n"
"FgQUC/TtgH8Y10v6VjaBhvHDOrJd43cwHwYDVR0jBBgwFoAUC/TtgH8Y10v6VjaB\n"
"hvHDOrJd43cwDwYDVR0TAQH/BAUwAwEB/zAaBgNVHREEEzARgglsb2NhbGhvc3SH\n"
"BH8AAAEwDQYJKoZIhvcNAQELBQADggEBAICizCiS/ri2PvIpV6PE5FTAUuz3uqU1\n"
"LUjis91XHpX6HxRPPiGGImGrFZK1EBBf+D4DJ4f7lgtttujsqNjxBUHXm+xxh4Wl\n"
"YGDNLdKacgaoyfRVrmYT+pU1oFPglSVKS3LNu9oaG1ich2hRPgB9mO8JW6bB9DR9\n"
"xV4DDrmOzpFr568HkcUZMtwvRexoJrBjJmj3Hbxgh2DwmLNpWZmrB8zkD/ck7AhV\n"
"yWNrY23VPAVLPvsxGgsaph7Jx2ZBQD8RYpqZvXzXiw65g0lj2e3PP65hPkETmp/z\n"
"+hf9/5a3zCdBMifaeXb6ALB/GqSzYWZg20OsmVKcCtJ8IMrMls4nbYU=\n"
"-----END CERTIFICATE-----\n";
}

inline const char* KeyPem() {
    return
"-----BEGIN PRIVATE KEY-----\n"
"MIIEvQIBADANBgkqhkiG9w0BAQEFAASCBKcwggSjAgEAAoIBAQDjop5Hz4Vze6EW\n"
"Rv1kVJ9US16L1IfSc92m9KZ/xuBEXy4O6l+GQaqDWBq9bViYToD4OQzWf4yrxMn2\n"
"fK0H8LRsx+gth95ST0Jd8r7g753rt5f20X2qcJt/8OTlOL+EevWh7ZjwphpOj6NJ\n"
"jdZTq002AFMYks4wlaL9aViXkP6hhY0o3zZpi2AD9LVOWkm8U0BvQmPPrekO1T7f\n"
"hJWlQ2sSK0uZ1TCvSORRzFNJ/UbY6hBf7Duuskve56M83h6qbM8LhjQ/h4bg5bCP\n"
"TtrMCQUa/4jrZn0Be5wzZAf9GmQBKmiac48ppInTPll66n6JBsnAa72+jkhywxII\n"
"w/Ee2bi5AgMBAAECggEAEsPxAak8Pn4IdGxPfwYBWPr6HTOc60bZNMZaE/JGgmho\n"
"xPrB+3C+IGQC108UdMDS/bOBSQz8gRwAzLiwMHWBwC52J8u5soYdad6FKQij137b\n"
"8JFKR2LPVNucWP+lvSOATJQoTZ1Z0ZRigQGn85+NZshd0Uqn5AYv6K1Wq+78aL7w\n"
"iZQaKPxQ2lP/CpuikWna4ioWgioeMVf6daqiXsYtOx9ddfLg3zKF/7UYR3kk1b9M\n"
"N2fg5IMz/M7wqTrcCOggymFPvzj4YjUE7WSLpTnDZXFjVK3OLGdRYco9pzDvvliT\n"
"GdbBzRvNiNSO6zIf0Ss2va3+HLHVggX08UzC+oASgQKBgQD24nxqr/9Uk9AwQ/CA\n"
"EIQyAuVMRpv9dHwa60e1EMwcKzNElG5VSZmQvKcMvtvHpeAJV3mtTjX/eGeDV3iG\n"
"ID88g2T2cnZ3XXKoB6S8oDatqWafs1z09xkQzjjyOUYonkBMvu6vU7Msd9qMx86r\n"
"r/QuDKZWhRc6K7Lf6SE5/reDgQKBgQDsCjB2WIjcHK0ikKmeN6TMkee/iV88FMgE\n"
"cUfc3tt3eQbRunoY/800c7SgMomdh9C8Tdrsgti1tizA1DygHVQRmrqzl0+FH/t4\n"
"YopHmJEzNuwHKydxoTQx6qHl6nd8cArrSWRx6Quvkwzcde70uET23OtWnoVNjekW\n"
"aMmTObHxOQKBgEz+75x6TSA8hSY4Wg4mmIPcYVS7hLS0GmxuyktO9MkoM/IEdLCG\n"
"pqz8GQEhmPuX4Noo/Nqu1KpbC7VrlzwFXJNryxYNNqMdcr+yuo7VTJg2h7nwv2Hq\n"
"mleiaSIp+JZ8XENTHK9zZCLPMkrLmcnzsyyVZ17+XPMYY83vMBydMvCBAoGBAICr\n"
"CUHp/yjlpOd7rkqmEHrHamo5qyVoOqRZUBAxl7cnzTTUjyxDfQwDqsnM4sFxwLJ1\n"
"Skq1BQcA+KJgz2+ErUgvbWjqqZlrFrzIEpL2sugVH1LFDmpdssMnIPvg9SNrPDiI\n"
"OG3z2L/rzA39Z7YVINrlEJCWNxpQqmfh1UghIkPZAoGAF8NKbdit2g4Mg1hUAAXm\n"
"2yjfH+DmrcT2NvJ5qs98BDNRqsRRD7Lx59t1bNFEXQefKxugeGRg2SsAOqZpx2Yf\n"
"6vPbZczTCq/SKSJQUy7UqqUrAQ+/jQaHXQf2qs1vgAFhWsCEQYkKh/wO5LEtvWoV\n"
"B25fNYkYz42niMQ6Q/eXfG8=\n"
"-----END PRIVATE KEY-----\n";
}

// Second fixture: CN=localhost, SAN DNS:localhost only (no IP).
// Used to prove that verifyServer=true checks IP literals against the SAN;
// the main fixture above contains IP:127.0.0.1 and would mask that check.
// Generated with:
//   openssl req -x509 -newkey rsa:2048 -nodes -keyout key.pem -out cert.pem \
//     -days 3650 -subj "/CN=localhost" -addext "subjectAltName=DNS:localhost"
inline const char* NoIpCertPem() {
    return
"-----BEGIN CERTIFICATE-----\n"
"MIIDHzCCAgegAwIBAgIUNR8ll+iaNEwgBDyCHh5Yfhe80tcwDQYJKoZIhvcNAQEL\n"
"BQAwFDESMBAGA1UEAwwJbG9jYWxob3N0MB4XDTI2MTExMDAzMjkxOFoXDTM2MTEw\n"
"NzAzMjkxOFowFDESMBAGA1UEAwwJbG9jYWxob3N0MIIBIjANBgkqhkiG9w0BAQEF\n"
"AAOCAQ8AMIIBCgKCAQEAlZYmAqyGmP4ec4f4pPQMdu9Ma5Qc/9DWHf9AhBDD+W/V\n"
"7OKesukbrSx5vvFYSCwi+uj3KToAkRWweZWqIVozSdfrrytcLjnWe2iXAH9XE/xI\n"
"EyywSIpi6efS8EPQdv6b/BXk0IknTTy0bYCZxvpC9/ledwzNIN1ChL9PdtObQXh7\n"
"AfiqpzrqAyCB/SbZ87lYOlG6LkOhr+G34oxdM0Wsivx91XcvRGo7VTVuq1WX25be\n"
"VYRiprIZZC2AkQPgdA8qJqhXnqweRgAYUJADQdZfeddgvY+qMJiBDowc9RryrkRH\n"
"WI4tx+c0eC5LKk1Q3FLK9hK78wxL9SyGi9RayOsbfQIDAQABo2kwZzAdBgNVHQ4E\n"
"FgQUpELCZLclI4pHnwBQKxi+hSxZ6g4wHwYDVR0jBBgwFoAUpELCZLclI4pHnwBQ\n"
"Kxi+hSxZ6g4wDwYDVR0TAQH/BAUwAwEB/zAUBgNVHREEDTALgglsb2NhbGhvc3Qw\n"
"DQYJKoZIhvcNAQELBQADggEBACk9ZYX5dY118nk20OXoc7Qi4AK1TvnzbFglLXLL\n"
"chAvjU4zTBLWMhUzY+RSLC+2vKAvyVIszdlH6pGQBSciNw8IaKJ/WHXA3IHoZkqW\n"
"+siA+5gj9ploJLZhyxNTrYv5/8TM2TT71RTfhybiR7XVEeZK+Lc3oZdAUpwhHi3g\n"
"vGs4sZg+xOz2A35Se1NxozwRcN18oQ+Wd4z4OTwtcxn2G3Ro2mcg7vJGZCryY4xe\n"
"kF9gb2P975pG4tgfcEFD+C8O5AaSf0DjGZ5/T0Eq6J+HXfOchn8spkwnwZSgD54F\n"
"fVYIQOk+ybZH2rrpzIsxzOe5uWTrxQ0CvBfxmE3rYOrPhc0=\n"
"-----END CERTIFICATE-----\n";
}

inline const char* NoIpKeyPem() {
    return
"-----BEGIN PRIVATE KEY-----\n"
"MIIEvQIBADANBgkqhkiG9w0BAQEFAASCBKcwggSjAgEAAoIBAQCVliYCrIaY/h5z\n"
"h/ik9Ax270xrlBz/0NYd/0CEEMP5b9Xs4p6y6RutLHm+8VhILCL66PcpOgCRFbB5\n"
"laohWjNJ1+uvK1wuOdZ7aJcAf1cT/EgTLLBIimLp59LwQ9B2/pv8FeTQiSdNPLRt\n"
"gJnG+kL3+V53DM0g3UKEv09205tBeHsB+KqnOuoDIIH9JtnzuVg6UbouQ6Gv4bfi\n"
"jF0zRayK/H3Vdy9EajtVNW6rVZfblt5VhGKmshlkLYCRA+B0DyomqFeerB5GABhQ\n"
"kANB1l9512C9j6owmIEOjBz1GvKuREdYji3H5zR4LksqTVDcUsr2ErvzDEv1LIaL\n"
"1FrI6xt9AgMBAAECggEAClSaP2kGyp4SIExtoYaxLa2NC4jpD8muX9f27qfxwNI2\n"
"ZeuophZvMOB3b/Ze8G0L5WQdXZ2B2IM08tChNThzflAJGMnXzeF0rIUmmIQy0VCE\n"
"8b4OVpQoDJtT9//W78DZqOkiKjyumCjvFPjipdk2ssVn/rTFndVp+Jz1sfEfMcAz\n"
"RxWiW4Rms6aNX7qAe69gVNjHedoeOCh9AMwdvdM35eKwXETu+AdbPaXNcO7Dg6Fi\n"
"T4yhRLIDY+ZoEAntrlUl158zTjLWN/yhggwmnC+g9eOorSGZnoQaqdUqzXKqiSx6\n"
"h7vtq/E/Fhjfl3lDVbYFd/U+mV10x2OPm8gOmHZRSQKBgQDEGki3EQ79Y4VNrOj9\n"
"IdqkxwUHNsO+EmVlwYYA4Hgt4K27YFFewP+n7yHmZ3xVM2f/MRlFs3sXL9a+6Tmy\n"
"ztwKSVb+RDQH6xyFLTvlAxV5pgVWDRQlVBReXf5sQN17Geitb4GKxKeuCc6D9a7P\n"
"RBGKHBSZVZoyZinulnWoyYoCwwKBgQDDRqj4KNnIpaTgBSJchsNv5xNwo+x7+lIP\n"
"UCJijHEWh1Gv2d4//9Wh71mbkVO/owqs3MHyOi8yvVgAwOdhVAr0m4idQwtZ9OqA\n"
"//ClEfFc+XSurLvYHT0j0xDg3DP3MVEY78+VVPwodkuL6KocvvrSyGsK0xA9QhEE\n"
"Xl44svgEvwKBgQCXf07Jzu3rp6TmOzzLwgmt3urthct23bNkBzvFFaUCnF7bMS/r\n"
"qeJYFI/19eDB2bLwHThO9reTVCvs1TT0BIdNkxcX3AzuSR6BbE6nP9ipYC8jKXt0\n"
"0x3hQXA6pWn1njB5PHmxgPehpoXawETKbuW18refNdioMvEWFzrSqNBsDQKBgGYB\n"
"9GRmGpY5CW7I39FLyK4dHMebqf59nf5H0x591Nl66M4e1n3CLBwCh2G/wer6xanV\n"
"TC83+83aoS0LmBL8rxhmYzAbhMOCMDog+NmSDO6PlUdmDl5vr6+WI1wDS9YWWhHX\n"
"vC17DpooaYB1kt+fWDFh5qDp7rLBX1hT345o1yzLAoGAJzpEcx/g+d8eW3ef+r0b\n"
"P2LqV0NVPV4+sgBeIxbGl7ajOxpCzZKPB5K90tD05fpddPMCBqCSEixkF0/M5XUb\n"
"Ypaa9Z/BIEtx6+oCh8k5dltus6JN0mrWIfRUyhpmYp442XM5otd1g6ctw9EYplqg\n"
"/dBmoIXYH4Vs0H4X5Nvwb0s=\n"
"-----END PRIVATE KEY-----\n";
}

}} // namespace MyProt::TestTls
