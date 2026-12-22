import unittest
from url import navigation


class NavigationTest(unittest.TestCase):
    def test_url_and_search(self):
        self.assertEqual(navigation(' example.org/a?q=1 '), 'https://example.org/a?q=1')
        self.assertEqual(navigation('http://192.168.1.1:8080/'), 'http://192.168.1.1:8080/')
        self.assertEqual(navigation('caffè Roma'), 'https://www.bing.com/search?q=caff%C3%A8%20Roma')
        self.assertEqual(navigation('radio'), 'https://www.bing.com/search?q=radio')

    def test_reject(self):
        for value in ['', 'file:///etc/passwd', 'javascript:alert(1)', 'chrome://settings',
                      'data:text/html,x', 'https://user:pass@example.org', 'https://',
                      'https://example.org:99999', 'https://example.org/\nx', 'x' * 2049]:
            with self.subTest(value=value), self.assertRaises(ValueError):
                navigation(value)


if __name__ == '__main__':
    unittest.main()
