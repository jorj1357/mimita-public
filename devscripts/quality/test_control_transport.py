import json
import socket
import threading
import unittest

from devscripts.dev_loop.control_transport import receive_control_message


class ControlTransportTests(unittest.TestCase):
    def test_fragmented_large_reply(self):
        message = {"accepted": True, "state": {"text": "é" * 80000}}
        encoded = (json.dumps(message, ensure_ascii=False) + "\n").encode("utf-8")
        sender, receiver = socket.socketpair()
        self.addCleanup(sender.close)
        self.addCleanup(receiver.close)

        def send_fragments():
            with sender:
                for offset in range(0, len(encoded), 997):
                    sender.sendall(encoded[offset:offset + 997])

        thread = threading.Thread(target=send_fragments)
        thread.start()
        try:
            self.assertEqual(receive_control_message(receiver), message)
        finally:
            receiver.close()
            thread.join(timeout=5)
        self.assertFalse(thread.is_alive())

    def test_incomplete_message_is_rejected(self):
        sender, receiver = socket.socketpair()
        with sender, receiver:
            sender.sendall(b'{"accepted":true}')
            sender.shutdown(socket.SHUT_WR)
            with self.assertRaisesRegex(ValueError, "terminator"):
                receive_control_message(receiver)

    def test_non_object_is_rejected(self):
        sender, receiver = socket.socketpair()
        with sender, receiver:
            sender.sendall(b'[]\n')
            with self.assertRaisesRegex(ValueError, "JSON object"):
                receive_control_message(receiver)


if __name__ == "__main__":
    unittest.main()
