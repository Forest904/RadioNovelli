"""Loopback-free contracts for slow navigation and iframe lifecycle."""
import struct
import unittest
from unittest.mock import Mock, patch

from bridge import ProtocolError, ReplyTimeout, YoutubePage


class YoutubePageTest(unittest.TestCase):
    def setUp(self):
        self.call = Mock()
        self.send = Mock()
        self.page = YoutubePage('https://example.test/player/', 'top', self.call,
                                self.send, {}, False)
        clock = patch('bridge.time.monotonic', return_value=100)
        self.now = clock.start()
        self.addCleanup(clock.stop)

    def test_slow_navigation_is_not_replayed(self):
        self.call.side_effect = [{}, {}, ReplyTimeout(), ReplyTimeout(),
                                 {'result': {'value': True}}]
        self.page.start()
        self.page.event('Page.domContentEventFired', {})
        self.page.health()
        self.send.assert_not_called()
        self.now.return_value = 110
        self.page.health()
        self.page.health()
        self.send.assert_called_once_with(b'R', b'1')
        self.assertEqual(sum(c.args[0] == 'Page.navigate' for c in self.call.call_args_list), 1)

    def test_missing_document_expires(self):
        self.call.return_value = {}
        self.page.start()
        self.now.return_value = 121
        with self.assertRaises(ProtocolError):
            self.page.health()
        self.send.assert_not_called()

    def test_ready_reply_at_deadline_cannot_publish(self):
        self.call.return_value = {}
        self.page.start()
        self.page.event('Page.frameNavigated', {'frame': {'url': self.page.url}})

        def late_reply(*args):
            self.now.return_value = 120
            return {'result': {'value': True}}

        self.call.side_effect = late_reply
        self.page.health()
        with self.assertRaises(ProtocolError):
            self.page.health()
        self.send.assert_not_called()

    def test_duplicate_play_and_failed_clear(self):
        self.page.ready = True
        self.call.side_effect = [{'result': {'value': True}}, ReplyTimeout()]
        command = {'video': 'abcdefghijk', 'attempt': 1}
        self.page.show(command)
        self.page.show(command)
        self.call.assert_called_once()
        with self.assertRaises(ReplyTimeout):
            self.page.clear()
        self.send.assert_called_once_with(b'M', struct.pack('<BI', 1, 1))
        self.assertFalse(self.page.accept_frame({'metadata': {'timestamp': 1e12}}))

    def test_jpeg_discards_frames_from_first_play(self):
        self.page.ready = self.page.capture = True
        self.call.return_value = {'result': {'value': True}}
        frame = {'metadata': {'timestamp': 15}}
        with patch('bridge.time.time', side_effect=[10, 20]):
            self.page.show({'video': 'abcdefghijk', 'attempt': 1})
            self.assertTrue(self.page.accept_frame(frame))
            self.page.clear()
            self.assertFalse(self.page.accept_frame(frame))
            self.page.show({'video': 'abcdefghijk', 'attempt': 2})
            self.assertFalse(self.page.accept_frame(frame))
            self.assertTrue(self.page.accept_frame({'metadata': {'timestamp': 21}}))
        self.assertEqual([c.args[0] for c in self.call.call_args_list
                          if c.args[0].startswith('Page.')],
                         ['Page.startScreencast', 'Page.stopScreencast', 'Page.startScreencast'])

    def test_unreachable_and_replaced_document(self):
        with self.assertRaises(ProtocolError):
            self.page.event('Page.frameNavigated', {'frame': {'unreachableUrl': self.page.url}})
        self.page.ready = True
        self.page.event('Page.frameNavigated', {'frame': {'parentId': 'top'}})
        with self.assertRaises(ProtocolError):
            self.page.event('Page.frameNavigated', {'frame': {'url': 'about:blank'}})

    def test_back_replay_ignores_stale_or_foreign_player(self):
        self.page.ready = True
        self.call.return_value = {'result': {'value': True}}
        self.page.event('Runtime.executionContextCreated', {'context': {
            'id': 7, 'auxData': {'isDefault': True, 'frameId': 'top'}}})

        def report(context, payload):
            self.page.event('Runtime.bindingCalled', {'name': 'radioYoutubeEvent',
                            'executionContextId': context, 'payload': payload})

        self.page.show({'video': 'abcdefghijk', 'attempt': 1})
        report(7, '[1,"blocked"]')
        self.send.assert_called_with(b'M', struct.pack('<BI', 3, 1))
        self.page.clear()
        self.page.show({'video': 'abcdefghijk', 'attempt': 2})
        self.send.reset_mock()
        report(7, '[1,"playing"]')
        report(8, '[2,"playing"]')
        report(7, '[2,"media",0,10,1001]')
        report(7, 'invalid')
        self.send.assert_not_called()
        report(7, '[2,"playing"]')
        self.page.event('Runtime.executionContextsCleared', {})
        report(7, '[2,"ended"]')
        self.send.assert_called_once_with(b'M', struct.pack('<BI', 4, 2))


if __name__ == '__main__':
    unittest.main()
