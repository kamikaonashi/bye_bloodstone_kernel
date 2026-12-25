/* SPDX-License-Identifier: GPL-2.0-only */
/* Cfg80211 adapters for the shipping non-MLO WCN3988 driver */
static int ms618_change_station(struct wiphy *w, struct wireless_dev *d,
		const u8 *mac, struct station_parameters *p)
{
	return d->netdev ? wlan_hdd_change_station(w, d->netdev, mac, p) : -EOPNOTSUPP;
}

static int ms618_change_beacon(struct wiphy *w, struct net_device *d,
		struct cfg80211_ap_update *p)
{
	return wlan_hdd_cfg80211_change_beacon(w, d, &p->beacon);
}

static int ms618_add_key(struct wiphy *w, struct wireless_dev *d, int link,
		u8 idx, enum nl80211_key_type type, const u8 *mac, struct key_params *p)
{
	if (!d->netdev || link > 0 || type == NL80211_KEYTYPE_CIGTK)
		return -EOPNOTSUPP;
	return wlan_hdd_cfg80211_add_key(w, d->netdev, link, idx,
			type == NL80211_KEYTYPE_PAIRWISE, mac, p);
}

static int ms618_get_key(struct wiphy *w, struct wireless_dev *d, int link,
		u8 idx, enum nl80211_key_type type, const u8 *mac, void *cookie,
		void (*cb)(void *, struct key_params *))
{
	if (!d->netdev || link > 0 || type == NL80211_KEYTYPE_CIGTK)
		return -EOPNOTSUPP;
	return wlan_hdd_cfg80211_get_key(w, d->netdev, link, idx,
			type == NL80211_KEYTYPE_PAIRWISE, mac, cookie, cb);
}

static int ms618_del_key(struct wiphy *w, struct wireless_dev *d, int link,
		u8 idx, enum nl80211_key_type type, const u8 *mac)
{
	if (!d->netdev || link > 0 || type == NL80211_KEYTYPE_CIGTK)
		return -EOPNOTSUPP;
	return wlan_hdd_cfg80211_del_key(w, d->netdev, link, idx,
			type == NL80211_KEYTYPE_PAIRWISE, mac);
}

static int ms618_set_wiphy_params(struct wiphy *w, int radio, u32 changed)
{
	return radio > 0 ? -EOPNOTSUPP : wlan_hdd_cfg80211_set_wiphy_params(w, changed);
}

static int ms618_set_txpower(struct wiphy *w, struct wireless_dev *d, int link,
		enum nl80211_tx_power_setting type, int mbm)
{
	return link > 0 ? -EOPNOTSUPP : wlan_hdd_cfg80211_set_txpower(w, d, type, mbm);
}

static int ms618_get_txpower(struct wiphy *w, struct wireless_dev *d, int link,
		unsigned int radio, int *dbm)
{
	if (link > 0 || radio)
		return -EOPNOTSUPP;
	return wlan_hdd_cfg80211_get_txpower(w, d, dbm);
}

static int ms618_remain_on_channel(struct wiphy *w, struct wireless_dev *d,
		struct ieee80211_channel *ch, unsigned int duration, u64 cookie,
		const u8 *addr)
{
	/* Driver uses the interface MAC; arbitrary ROC addresses are unsupported. */
	if (addr && (!d->netdev || !ether_addr_equal(addr, d->netdev->dev_addr)))
		return -EOPNOTSUPP;
	return wlan_hdd_cfg80211_remain_on_channel(w, d, ch, duration, cookie);
}

static int ms618_default_mgmt_key(struct wiphy *w, struct wireless_dev *d,
		int link, u8 idx)
{
	if (!d->netdev || link > 0)
		return -EOPNOTSUPP;
	return wlan_hdd_set_default_mgmt_key(w, d->netdev, link, idx);
}

static int ms618_default_beacon_key(struct wiphy *w, struct wireless_dev *d,
		int link, u8 idx)
{
	if (!d->netdev || link > 0)
		return -EOPNOTSUPP;
	return wlan_hdd_cfg80211_set_default_beacon_key(w, d->netdev, link, idx);
}

static int ms618_dump_station(struct wiphy *w, struct wireless_dev *d,
		int idx, u8 *mac, struct station_info *p)
{
	return d->netdev ? wlan_hdd_cfg80211_dump_station(w, d->netdev, idx, mac, p) : -EOPNOTSUPP;
}

static int ms618_get_station(struct wiphy *w, struct wireless_dev *d,
		const u8 *mac, struct station_info *p)
{
	return d->netdev ? wlan_hdd_cfg80211_get_station(w, d->netdev, mac, p) : -EOPNOTSUPP;
}

static int ms618_del_station(struct wiphy *w, struct wireless_dev *d,
		struct station_del_parameters *p)
{
	return d->netdev ? wlan_hdd_cfg80211_del_station(w, d->netdev, p) : -EOPNOTSUPP;
}

static int ms618_add_station(struct wiphy *w, struct wireless_dev *d,
		const u8 *mac, struct station_parameters *p)
{
	return d->netdev ? wlan_hdd_cfg80211_add_station(w, d->netdev, mac, p) : -EOPNOTSUPP;
}

#ifdef FEATURE_WLAN_TDLS
static int ms618_tdls_mgmt(struct wiphy *w, struct net_device *d, const u8 *peer,
		int link, u8 action, u8 dialog, u16 status, u32 cap, bool init,
		const u8 *buf, size_t len)
{
	return link > 0 ? -EOPNOTSUPP : wlan_hdd_cfg80211_tdls_mgmt(w, d, peer,
			action, dialog, status, cap, init, buf, len);
}
#endif

#ifdef FEATURE_MONITOR_MODE_SUPPORT
static int ms618_set_mon_ch(struct wiphy *w, struct net_device *d,
		struct cfg80211_chan_def *ch)
{
	return wlan_hdd_cfg80211_set_mon_ch(w, ch);
}
#endif

static int ms618_set_chainmask(struct wiphy *w, int radio, u32 tx, u32 rx)
{
	return radio > 0 ? -EOPNOTSUPP : wlan_hdd_cfg80211_set_chainmask(w, tx, rx);
}

static int ms618_get_chainmask(struct wiphy *w, int radio, u32 *tx, u32 *rx)
{
	return radio > 0 ? -EOPNOTSUPP : wlan_hdd_cfg80211_get_chainmask(w, tx, rx);
}
