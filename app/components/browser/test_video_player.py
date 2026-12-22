import unittest
from unittest.mock import patch

from video_player import VideoPlayer, watch_url


class VideoPlayerTest(unittest.TestCase):
    url = 'https://www.youtube.com/watch?v=abcXYZ_123-'

    def test_supported_links_are_canonical(self):
        for address in (self.url + '&list=test', 'https://youtu.be/abcXYZ_123-?t=10',
                        'https://m.youtube.com/shorts/abcXYZ_123-'):
            with self.subTest(address=address):
                self.assertEqual(watch_url(address), self.url)

    def test_only_single_public_video_id(self):
        for address in ('https://youtube.com.example/watch?v=abcXYZ_123-',
                        self.url.replace('www.', 'me@www.'), self.url + '&v=abcdefghijk',
                        self.url.replace('https:', 'http:'), 'file:///etc/passwd',
                        'https://[', 'https://www.youtube.com/watch?v=../payload',
                        'https://www.youtube.com/results?search_query=abcXYZ_123-'):
            with self.subTest(address=address):
                self.assertIsNone(watch_url(address))

    @patch('video_player.os.killpg')
    @patch('video_player.subprocess.Popen')
    def test_single_process_group_and_idempotent_back(self, spawn, kill_group):
        player = VideoPlayer()
        with self.assertRaises(ValueError):
            player.start('file:///tmp/clip')
        spawn.assert_not_called()
        player.start(self.url + '&list=test')
        self.assertEqual(spawn.call_args.args[0][-2:], ['--', self.url])
        self.assertTrue(spawn.call_args.kwargs['start_new_session'])
        with self.assertRaises(ValueError):
            player.start(self.url)
        player.close()
        player.close()
        self.assertEqual(kill_group.call_count, 2)
        self.assertIsNone(player.process)
