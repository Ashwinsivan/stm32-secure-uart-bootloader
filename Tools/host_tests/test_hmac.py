import hashlib
import hmac


def main():
    key = bytes(range(32))
    image = bytes(range(64))
    message = b"IMG1" + (7).to_bytes(4, "little") + len(image).to_bytes(4, "little") + image
    expected = "9f6759e66827e33396ba29a0003fb1b8ba7fc0a386cac098db718ca94ca3c735"
    actual = hmac.new(b"image-key", b"IMG1" + (1).to_bytes(4, "little") +
                      (4).to_bytes(4, "little") + bytes([1, 2, 3, 4]),
                      hashlib.sha256).hexdigest()
    assert actual == expected
    print("Python HMAC-SHA256 cross-check passed")


if __name__ == "__main__":
    main()
