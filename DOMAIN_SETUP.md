# pocketink.net

Local development and static builds work without DNS. No public domain change has been applied. Recheck the [GitHub Pages DNS table](https://docs.github.com/en/pages/configuring-a-custom-domain-for-your-github-pages-site/managing-a-custom-domain-for-your-github-pages-site) before making approved changes.

1. Obtain DNS and publication approval. In the **PocketInk organization** settings, open Pages and add pocketink.net for [domain verification](https://docs.github.com/en/pages/configuring-a-custom-domain-for-your-github-pages-site/verifying-your-custom-domain-for-github-pages). Add exactly the TXT name and token GitHub provides. Verify ownership and retain the record. Avoid wildcard DNS.
2. In repository Settings → Pages select GitHub Actions. Configure the github-pages environment with required reviewers. Set the custom domain to pocketink.net and save it before pointing traffic at GitHub. The static CNAME file documents the intended host. Actions-based Pages relies on the repository setting.
3. Configure the apex and www records below after reviewing any existing records and preserving mail and unrelated services.

| Host | Type | Targets, one per record |
| --- | --- | --- |
| @ | A | 185.199.108.153, 185.199.109.153, 185.199.110.153, 185.199.111.153 |
| @ | AAAA if using IPv6 | 2606:50c0:8000::153, 2606:50c0:8001::153, 2606:50c0:8002::153, 2606:50c0:8003::153 |
| www | CNAME | pocketink.github.io. |

Use the organization hostname without a repository path. Verify with `dig +short pocketink.net A`, `dig +short pocketink.net AAAA` and `dig +short www.pocketink.net CNAME`. DNS propagation and certificate provisioning can take up to 24 hours. Wait for the certificate and enable **Enforce HTTPS**.

Trigger the approved Deploy PocketInk workflow. Check the apex, www redirect to the apex, canonical links, /sitemap.xml, /robots.txt and /install/. Confirm published manifests and images resolve over same-origin HTTPS. Remove stale DNS records before disconnecting a site to prevent takeover.
