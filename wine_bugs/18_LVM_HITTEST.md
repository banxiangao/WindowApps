# ListView 详细视图中，点击一行最左边 4 个像素没有反应

| | |
|---|---|
| 建议的英文标题 | comctl32/listview: LVM_HITTEST misses the leftmost 4 pixels of a row in report view |
| 组件 | comctl32 |
| 版本 | Wine 11.19 实测有问题；12.0-rc3 受影响的代码相同，还没有运行（正在排队编译） |

源码中加粗并带 ► 的行是受影响的位置。分析过程使用了 AI 工具，测试结果来自实际运行。

## 1. 源码

**`dlls/comctl32/listview.c`**，函数 `LISTVIEW_HitTest`，第 7626–7786 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/comctl32/listview.c#L7626-L7786)）。Wine 11.19 中完全相同（从第 7626 行开始）。

<pre>
   7626  static INT LISTVIEW_HitTest(const LISTVIEW_INFO *infoPtr, LPLVHITTESTINFO lpht, BOOL subitem, BOOL select)
   7627  {
   7628      WCHAR szDispText[DISP_TEXT_SIZE] = { '\0' };
   7629      RECT rcBox, rcBounds, rcState, rcIcon, rcLabel, rcSearch;
   7630      POINT Origin, Position, opt;
   7631      BOOL is_fullrow;
   7632      LVITEMW lvItem;
   7633      ITERATOR i;
   7634      INT iItem;
   7635      
   7636      TRACE("(pt=%s, subitem=%d, select=%d)\n", wine_dbgstr_point(&amp;lpht-&gt;pt), subitem, select);
   7637      
   7638      lpht-&gt;flags = 0;
   7639      lpht-&gt;iItem = -1;
   7640      if (subitem) lpht-&gt;iSubItem = 0;
   7641  
   7642      LISTVIEW_GetOrigin(infoPtr, &amp;Origin);
   7643  
   7644      /* set whole list relation flags */
   7645      if (subitem &amp;&amp; infoPtr-&gt;uView == LV_VIEW_DETAILS)
   7646      {
   7647          /* LVM_SUBITEMHITTEST checks left bound of possible client area */
   7648          if (infoPtr-&gt;rcList.left &gt; lpht-&gt;pt.x &amp;&amp; Origin.x &lt; lpht-&gt;pt.x)
   7649              lpht-&gt;flags |= LVHT_TOLEFT;
   7650  
   7651          if (lpht-&gt;pt.y &lt; infoPtr-&gt;rcList.top &amp;&amp; lpht-&gt;pt.y &gt;= 0)
   7652              opt.y = lpht-&gt;pt.y + infoPtr-&gt;rcList.top;
   7653          else
   7654              opt.y = lpht-&gt;pt.y;
   7655  
   7656          if (infoPtr-&gt;rcList.bottom &lt; opt.y)
   7657              lpht-&gt;flags |= LVHT_BELOW;
   7658      }
   7659      else
   7660      {
   7661          if (infoPtr-&gt;rcList.left &gt; lpht-&gt;pt.x)
   7662              lpht-&gt;flags |= LVHT_TOLEFT;
   7663          else if (infoPtr-&gt;rcList.right &lt; lpht-&gt;pt.x)
   7664              lpht-&gt;flags |= LVHT_TORIGHT;
   7665  
   7666          if (infoPtr-&gt;rcList.top &gt; lpht-&gt;pt.y)
   7667              lpht-&gt;flags |= LVHT_ABOVE;
   7668          else if (infoPtr-&gt;rcList.bottom &lt; lpht-&gt;pt.y)
   7669              lpht-&gt;flags |= LVHT_BELOW;
   7670      }
   7671  
   7672      /* even if item is invalid try to find subitem */
   7673      if (infoPtr-&gt;uView == LV_VIEW_DETAILS &amp;&amp; subitem)
   7674      {
   7675          RECT *pRect;
   7676          INT j;
   7677  
   7678          opt.x = lpht-&gt;pt.x - Origin.x;
   7679  
   7680          lpht-&gt;iSubItem = -1;
   7681          for (j = 0; j &lt; DPA_GetPtrCount(infoPtr-&gt;hdpaColumns); j++)
   7682          {
   7683              pRect = &amp;LISTVIEW_GetColumnInfo(infoPtr, j)-&gt;rcHeader;
   7684  
   7685              if ((opt.x &gt;= pRect-&gt;left) &amp;&amp; (opt.x &lt; pRect-&gt;right))
   7686              {
   7687                  lpht-&gt;iSubItem = j;
   7688                  break;
   7689              }
   7690          }
   7691          TRACE("lpht-&gt;iSubItem=%d\n", lpht-&gt;iSubItem);
   7692  
   7693          /* if we're outside horizontal columns bounds there's nothing to test further */
   7694          if (lpht-&gt;iSubItem == -1)
   7695          {
   7696              lpht-&gt;iItem = -1;
   7697              lpht-&gt;flags = LVHT_NOWHERE;
   7698              return -1;
   7699          }
   7700      }
   7701  
   7702      TRACE("lpht-&gt;flags=0x%x\n", lpht-&gt;flags);
   7703      if (lpht-&gt;flags) return -1;
   7704  
   7705      lpht-&gt;flags |= LVHT_NOWHERE;
   7706  
   7707      /* first deal with the large items */
   7708      rcSearch.left = lpht-&gt;pt.x;
   7709      rcSearch.top = lpht-&gt;pt.y;
   7710      rcSearch.right = rcSearch.left + 1;
   7711      rcSearch.bottom = rcSearch.top + 1;
   7712  
   7713      iterator_frameditems(&amp;i, infoPtr, &amp;rcSearch);
   7714      iterator_next(&amp;i); /* go to first item in the sequence */
   7715      iItem = i.nItem;
   7716      iterator_destroy(&amp;i);
   7717  
   7718      TRACE("lpht-&gt;iItem=%d\n", iItem);
   7719      if (iItem == -1) return -1;
   7720  
   7721      lvItem.mask = LVIF_STATE | LVIF_TEXT;
   7722      if (infoPtr-&gt;uView == LV_VIEW_DETAILS) lvItem.mask |= LVIF_INDENT;
   7723      lvItem.stateMask = LVIS_STATEIMAGEMASK;
   7724      if (infoPtr-&gt;uView == LV_VIEW_ICON) lvItem.stateMask |= LVIS_FOCUSED;
   7725      lvItem.iItem = iItem;
   7726      lvItem.iSubItem = subitem ? lpht-&gt;iSubItem : 0;
   7727      lvItem.pszText = szDispText;
   7728      lvItem.cchTextMax = DISP_TEXT_SIZE;
   7729      if (!LISTVIEW_GetItemW(infoPtr, &amp;lvItem)) return -1;
   7730      if (!infoPtr-&gt;bFocus) lvItem.state &amp;= ~LVIS_FOCUSED;
   7731  
   7732      LISTVIEW_GetItemMetrics(infoPtr, &amp;lvItem, &amp;rcBox, NULL, &amp;rcIcon, &amp;rcState, &amp;rcLabel);
<b>►  7733      LISTVIEW_GetItemOrigin(infoPtr, iItem, &amp;Position);</b>
<b>►  7734      opt.x = lpht-&gt;pt.x - Position.x - Origin.x;</b>
   7735  
   7736      if (lpht-&gt;pt.y &lt; infoPtr-&gt;rcList.top &amp;&amp; lpht-&gt;pt.y &gt;= 0)
   7737          opt.y = lpht-&gt;pt.y - Position.y - Origin.y + infoPtr-&gt;rcList.top;
   7738      else
   7739          opt.y = lpht-&gt;pt.y - Position.y - Origin.y;
   7740  
   7741      if (infoPtr-&gt;uView == LV_VIEW_DETAILS)
   7742      {
   7743          rcBounds = rcBox;
   7744          if (infoPtr-&gt;dwLvExStyle &amp; LVS_EX_FULLROWSELECT)
   7745              opt.x = lpht-&gt;pt.x - Origin.x;
   7746      }
   7747      else
   7748      {
   7749          UnionRect(&amp;rcBounds, &amp;rcIcon, &amp;rcLabel);
   7750          UnionRect(&amp;rcBounds, &amp;rcBounds, &amp;rcState);
   7751      }
   7752      TRACE("rcBounds=%s\n", wine_dbgstr_rect(&amp;rcBounds));
<b>►  7753      if (!PtInRect(&amp;rcBounds, opt)) return -1;</b>
   7754  
   7755      /* That's a special case - row rectangle is used as item rectangle and
   7756         returned flags contain all item parts. */
   7757      is_fullrow = (infoPtr-&gt;uView == LV_VIEW_DETAILS) &amp;&amp; ((infoPtr-&gt;dwLvExStyle &amp; LVS_EX_FULLROWSELECT) || (infoPtr-&gt;dwStyle &amp; LVS_OWNERDRAWFIXED));
   7758  
   7759      if (PtInRect(&amp;rcIcon, opt))
   7760          lpht-&gt;flags |= LVHT_ONITEMICON;
   7761      else if (PtInRect(&amp;rcLabel, opt))
   7762          lpht-&gt;flags |= LVHT_ONITEMLABEL;
   7763      else if (infoPtr-&gt;himlState &amp;&amp; PtInRect(&amp;rcState, opt))
   7764          lpht-&gt;flags |= LVHT_ONITEMSTATEICON;
   7765      if (is_fullrow &amp;&amp; !(lpht-&gt;flags &amp; LVHT_ONITEM))
   7766      {
   7767          lpht-&gt;flags = LVHT_ONITEM | LVHT_ABOVE;
   7768      }
   7769      if (lpht-&gt;flags &amp; LVHT_ONITEM)
   7770          lpht-&gt;flags &amp;= ~LVHT_NOWHERE;
   7771      TRACE("lpht-&gt;flags=0x%x\n", lpht-&gt;flags); 
   7772  
   7773      if (select &amp;&amp; !is_fullrow)
   7774      {
   7775          if (infoPtr-&gt;uView == LV_VIEW_DETAILS)
   7776          {
   7777              /* get main item bounds */
   7778              lvItem.iSubItem = 0;
   7779              LISTVIEW_GetItemMetrics(infoPtr, &amp;lvItem, &amp;rcBox, NULL, &amp;rcIcon, &amp;rcState, &amp;rcLabel);
   7780              UnionRect(&amp;rcBounds, &amp;rcIcon, &amp;rcLabel);
   7781              UnionRect(&amp;rcBounds, &amp;rcBounds, &amp;rcState);
   7782          }
<b>►  7783          if (!PtInRect(&amp;rcBounds, opt)) iItem = -1;</b>
   7784      }
   7785      return lpht-&gt;iItem = iItem;
   7786  }
</pre>

位置和矩形由下面两个函数计算：

**`dlls/comctl32/listview.c`**，函数 `LISTVIEW_GetItemOrigin`，第 2286–2309 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/comctl32/listview.c#L2286-L2309)）。Wine 11.19 中完全相同（从第 2286 行开始）。

<pre>
   2286  static void LISTVIEW_GetItemOrigin(const LISTVIEW_INFO *infoPtr, INT nItem, LPPOINT lpptPosition)
   2287  {
   2288      assert(nItem &gt;= 0 &amp;&amp; nItem &lt; infoPtr-&gt;nItemCount);
   2289  
   2290      if ((infoPtr-&gt;uView == LV_VIEW_SMALLICON) || (infoPtr-&gt;uView == LV_VIEW_ICON))
   2291      {
   2292          lpptPosition-&gt;x = (LONG_PTR)DPA_GetPtr(infoPtr-&gt;hdpaPosX, nItem);
   2293          lpptPosition-&gt;y = (LONG_PTR)DPA_GetPtr(infoPtr-&gt;hdpaPosY, nItem);
   2294      }
   2295      else if (infoPtr-&gt;uView == LV_VIEW_LIST)
   2296      {
   2297          INT nCountPerColumn = LISTVIEW_GetCountPerColumn(infoPtr);
   2298          lpptPosition-&gt;x = nItem / nCountPerColumn * infoPtr-&gt;nItemWidth;
   2299          lpptPosition-&gt;y = nItem % nCountPerColumn * infoPtr-&gt;nItemHeight;
   2300      }
   2301      else /* LV_VIEW_DETAILS */
   2302      {
<b>►  2303          lpptPosition-&gt;x = REPORT_MARGINX;</b>
   2304          /* item is always at zero indexed column */
   2305          if (DPA_GetPtrCount(infoPtr-&gt;hdpaColumns) &gt; 0)
   2306              lpptPosition-&gt;x += LISTVIEW_GetColumnInfo(infoPtr, 0)-&gt;rcHeader.left;
   2307          lpptPosition-&gt;y = nItem * infoPtr-&gt;nItemHeight;
   2308      }
   2309  }
</pre>

**`dlls/comctl32/listview.c`**，函数 `LISTVIEW_GetItemMetrics`，第 2353–2582 行（[在线查看](https://github.com/wine-mirror/wine/blob/wine-12.0-rc3/dlls/comctl32/listview.c#L2353-L2582)）。Wine 11.19 中完全相同（从第 2353 行开始）。

<pre>
   2353  static void LISTVIEW_GetItemMetrics(const LISTVIEW_INFO *infoPtr, const LVITEMW *lpLVItem,
   2354                                      LPRECT lprcBox, LPRECT lprcSelectBox,
   2355                                      LPRECT lprcIcon, LPRECT lprcStateIcon, LPRECT lprcLabel)
   2356  {
   2357      BOOL doSelectBox = FALSE, doIcon = FALSE, doLabel = FALSE, oversizedBox = FALSE;
   2358      RECT Box, SelectBox, Icon, Label;
   2359      COLUMN_INFO *lpColumnInfo = NULL;
   2360      SIZE labelSize = { 0, 0 };
   2361  
   2362      TRACE("(lpLVItem=%s)\n", debuglvitem_t(lpLVItem, TRUE));
   2363  
   2364      /* Be smart and try to figure out the minimum we have to do */
   2365      if (lpLVItem-&gt;iSubItem) assert(infoPtr-&gt;uView == LV_VIEW_DETAILS);
   2366      if (infoPtr-&gt;uView == LV_VIEW_ICON &amp;&amp; (lprcBox || lprcLabel))
   2367      {
   2368          assert((lpLVItem-&gt;mask &amp; LVIF_STATE) &amp;&amp; (lpLVItem-&gt;stateMask &amp; LVIS_FOCUSED));
   2369          if (lpLVItem-&gt;state &amp; LVIS_FOCUSED) oversizedBox = doLabel = TRUE;
   2370      }
   2371      if (lprcSelectBox) doSelectBox = TRUE;
   2372      if (lprcLabel) doLabel = TRUE;
   2373      if (doLabel || lprcIcon || lprcStateIcon) doIcon = TRUE;
   2374      if (doSelectBox)
   2375      {
   2376          doIcon = TRUE;
   2377          doLabel = TRUE;
   2378      }
   2379  
   2380      /************************************************************/
   2381      /* compute the box rectangle (it should be cheap to do)     */
   2382      /************************************************************/
   2383      if (lpLVItem-&gt;iSubItem || infoPtr-&gt;uView == LV_VIEW_DETAILS)
   2384          lpColumnInfo = LISTVIEW_GetColumnInfo(infoPtr, lpLVItem-&gt;iSubItem);
   2385  
   2386      if (lpLVItem-&gt;iSubItem)    
   2387      {
   2388          Box = lpColumnInfo-&gt;rcHeader;
   2389      }
   2390      else
   2391      {
   2392          Box.left = 0;
   2393          Box.right = infoPtr-&gt;nItemWidth;
   2394      }
   2395      Box.top = 0;
   2396      Box.bottom = infoPtr-&gt;nItemHeight;
   2397  
   2398      /******************************************************************/
   2399      /* compute ICON bounding box (ala LVM_GETITEMRECT) and STATEICON  */
   2400      /******************************************************************/
   2401      if (doIcon)
   2402      {
   2403          LONG state_width = 0;
   2404  
   2405          if (infoPtr-&gt;himlState &amp;&amp; lpLVItem-&gt;iSubItem == 0)
   2406              state_width = infoPtr-&gt;iconStateSize.cx;
   2407  
   2408          if (infoPtr-&gt;uView == LV_VIEW_ICON)
   2409          {
   2410              Icon.left   = Box.left + state_width;
   2411              if (infoPtr-&gt;himlNormal)
   2412                  Icon.left += (infoPtr-&gt;nItemWidth - infoPtr-&gt;iconSize.cx - state_width) / 2;
   2413              Icon.top    = Box.top + ICON_TOP_PADDING;
   2414              Icon.right  = Icon.left;
   2415              Icon.bottom = Icon.top;
   2416              if (infoPtr-&gt;himlNormal)
   2417              {
   2418                  Icon.right  += infoPtr-&gt;iconSize.cx;
   2419                  Icon.bottom += infoPtr-&gt;iconSize.cy;
   2420              }
   2421          }
   2422          else /* LV_VIEW_SMALLICON, LV_VIEW_LIST or LV_VIEW_DETAILS */
   2423          {
   2424              Icon.left   = Box.left + state_width;
   2425  
   2426              if (infoPtr-&gt;uView == LV_VIEW_DETAILS &amp;&amp; lpLVItem-&gt;iSubItem == 0)
   2427              {
   2428                  /* we need the indent in report mode */
   2429                  assert(lpLVItem-&gt;mask &amp; LVIF_INDENT);
<b>►  2430                  Icon.left += infoPtr-&gt;iconSize.cx * lpLVItem-&gt;iIndent + REPORT_MARGINX;</b>
   2431              }
   2432  
   2433              Icon.top    = Box.top;
   2434              Icon.right  = Icon.left;
   2435              if (infoPtr-&gt;himlSmall &amp;&amp;
   2436                  (!lpColumnInfo || lpLVItem-&gt;iSubItem == 0 ||
   2437                   ((infoPtr-&gt;dwLvExStyle &amp; LVS_EX_SUBITEMIMAGES) &amp;&amp; lpLVItem-&gt;iImage != I_IMAGECALLBACK)))
   2438                  Icon.right += infoPtr-&gt;iconSize.cx;
   2439              Icon.bottom = Icon.top + infoPtr-&gt;iconSize.cy;
   2440          }
   2441          if(lprcIcon) *lprcIcon = Icon;
   2442          TRACE("    - icon=%s\n", wine_dbgstr_rect(&amp;Icon));
   2443  
   2444          /* TODO: is this correct? */
   2445          if (lprcStateIcon)
   2446          {
   2447              lprcStateIcon-&gt;left = Icon.left - state_width;
   2448              lprcStateIcon-&gt;right = Icon.left;
   2449              lprcStateIcon-&gt;top = Icon.top;
   2450              lprcStateIcon-&gt;bottom = lprcStateIcon-&gt;top + infoPtr-&gt;iconSize.cy;
   2451              TRACE("    - state icon=%s\n", wine_dbgstr_rect(lprcStateIcon));
   2452          }
   2453       }
   2454       else Icon.right = 0;
   2455  
   2456      /************************************************************/
   2457      /* compute LABEL bounding box (ala LVM_GETITEMRECT)         */
   2458      /************************************************************/
   2459      if (doLabel)
   2460      {
   2461          /* calculate how far to the right can the label stretch */
   2462          Label.right = Box.right;
   2463          if (infoPtr-&gt;uView == LV_VIEW_DETAILS)
   2464          {
   2465              if (lpLVItem-&gt;iSubItem == 0)
   2466              {
   2467                  /* we need a zero based rect here */
   2468                  Label = lpColumnInfo-&gt;rcHeader;
   2469                  OffsetRect(&amp;Label, -Label.left, 0);
   2470              }
   2471          }
   2472  
   2473          if (lpLVItem-&gt;iSubItem || ((infoPtr-&gt;dwStyle &amp; LVS_OWNERDRAWFIXED) &amp;&amp; infoPtr-&gt;uView == LV_VIEW_DETAILS))
   2474          {
   2475             labelSize.cx = infoPtr-&gt;nItemWidth;
   2476             labelSize.cy = infoPtr-&gt;nItemHeight;
   2477             goto calc_label;
   2478          }
   2479          
   2480          /* we need the text in non owner draw mode */
   2481          assert(lpLVItem-&gt;mask &amp; LVIF_TEXT);
   2482          if (is_text(lpLVItem-&gt;pszText))
   2483          {
   2484              HFONT hFont = infoPtr-&gt;hFont ? infoPtr-&gt;hFont : infoPtr-&gt;hDefaultFont;
   2485              HDC hdc = GetDC(infoPtr-&gt;hwndSelf);
   2486              HFONT hOldFont = SelectObject(hdc, hFont);
   2487              UINT uFormat;
   2488              RECT rcText;
   2489  
   2490              /* compute rough rectangle where the label will go */
   2491              SetRectEmpty(&amp;rcText);
   2492              rcText.right = infoPtr-&gt;nItemWidth - TRAILING_LABEL_PADDING;
   2493              rcText.bottom = infoPtr-&gt;nItemHeight;
   2494              if (infoPtr-&gt;uView == LV_VIEW_ICON)
   2495                  rcText.bottom -= ICON_TOP_PADDING + infoPtr-&gt;iconSize.cy + ICON_BOTTOM_PADDING;
   2496  
   2497              /* now figure out the flags */
   2498              if (infoPtr-&gt;uView == LV_VIEW_ICON)
   2499                  uFormat = oversizedBox ? LV_FL_DT_FLAGS : LV_ML_DT_FLAGS;
   2500              else
   2501                  uFormat = LV_SL_DT_FLAGS;
   2502              
   2503              DrawTextW (hdc, lpLVItem-&gt;pszText, -1, &amp;rcText, uFormat | DT_CALCRECT);
   2504  
   2505              if (rcText.right != rcText.left)
   2506                  labelSize.cx = min(rcText.right - rcText.left + TRAILING_LABEL_PADDING, infoPtr-&gt;nItemWidth);
   2507  
   2508              labelSize.cy = rcText.bottom - rcText.top;
   2509  
   2510              SelectObject(hdc, hOldFont);
   2511              ReleaseDC(infoPtr-&gt;hwndSelf, hdc);
   2512          }
   2513  
   2514  calc_label:
   2515          if (infoPtr-&gt;uView == LV_VIEW_ICON)
   2516          {
   2517              Label.left = Box.left + (infoPtr-&gt;nItemWidth - labelSize.cx) / 2;
   2518              Label.top  = Box.top + ICON_TOP_PADDING_HITABLE +
   2519                           infoPtr-&gt;iconSize.cy + ICON_BOTTOM_PADDING;
   2520              Label.right = Label.left + labelSize.cx;
   2521              Label.bottom = Label.top + infoPtr-&gt;nItemHeight;
   2522              if (!oversizedBox &amp;&amp; labelSize.cy &gt; infoPtr-&gt;ntmHeight)
   2523              {
   2524                  labelSize.cy = min(Box.bottom - Label.top, labelSize.cy);
   2525                  labelSize.cy /= infoPtr-&gt;ntmHeight;
   2526                  labelSize.cy = max(labelSize.cy, 1);
   2527                  labelSize.cy *= infoPtr-&gt;ntmHeight;
   2528               }
   2529               Label.bottom = Label.top + labelSize.cy + HEIGHT_PADDING;
   2530          }
   2531          else if (infoPtr-&gt;uView == LV_VIEW_DETAILS)
   2532          {
   2533              Label.left = Icon.right;
   2534              Label.top = Box.top;
   2535              Label.right = lpLVItem-&gt;iSubItem ? lpColumnInfo-&gt;rcHeader.right :
   2536                            lpColumnInfo-&gt;rcHeader.right - lpColumnInfo-&gt;rcHeader.left;
   2537              Label.bottom = Label.top + infoPtr-&gt;nItemHeight;
   2538          }
   2539          else /* LV_VIEW_SMALLICON or LV_VIEW_LIST */
   2540          {
   2541              Label.left = Icon.right;
   2542              Label.top = Box.top;
   2543              Label.right = min(Label.left + labelSize.cx, Label.right);
   2544              Label.bottom = Label.top + infoPtr-&gt;nItemHeight;
   2545          }
   2546    
   2547          if (lprcLabel) *lprcLabel = Label;
   2548          TRACE("    - label=%s\n", wine_dbgstr_rect(&amp;Label));
   2549      }
   2550  
   2551      /************************************************************/
   2552      /* compute SELECT bounding box                              */
   2553      /************************************************************/
   2554      if (doSelectBox)
   2555      {
   2556          if (infoPtr-&gt;uView == LV_VIEW_DETAILS)
   2557          {
   2558              SelectBox.left = Icon.left;
   2559              SelectBox.top = Box.top;
   2560              SelectBox.bottom = Box.bottom;
   2561  
   2562              if (labelSize.cx)
   2563                  SelectBox.right = min(Label.left + labelSize.cx, Label.right);
   2564              else
   2565                  SelectBox.right = min(Label.left + MAX_EMPTYTEXT_SELECT_WIDTH, Label.right);
   2566          }
   2567          else
   2568          {
   2569              UnionRect(&amp;SelectBox, &amp;Icon, &amp;Label);
   2570          }
   2571          if (lprcSelectBox) *lprcSelectBox = SelectBox;
   2572          TRACE("    - select box=%s\n", wine_dbgstr_rect(&amp;SelectBox));
   2573      }
   2574  
   2575      /* Fix the Box if necessary */
   2576      if (lprcBox)
   2577      {
   2578          if (oversizedBox) UnionRect(lprcBox, &amp;Box, &amp;Label);
   2579          else *lprcBox = Box;
   2580      }
   2581      TRACE("    - box=%s\n", wine_dbgstr_rect(&amp;Box));
   2582  }
</pre>

## 2. 触发条件

详细视图（`LVS_REPORT`），没有设置 `LVS_EX_FULLROWSELECT`。表中是 `LVM_HITTEST` 在一行最左边第 0–6 像素处返回的行号，-1 表示没有点中。有没有图标，结果相同。

### 触发条件 1：旧版控件（v5，程序没有声明使用新版控件）

| | 0 | 1 | 2 | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|---|---|
| Windows | -1 | -1 | 0 | 0 | 0 | 0 | 0 |
| Wine | -1 | -1 | **-1** | **-1** | 0 | 0 | 0 |

### 触发条件 2：新版控件（v6）

| | 0 | 1 | 2 | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|---|---|
| Windows | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| Wine | **-1** | **-1** | **-1** | **-1** | 0 | 0 | 0 |

Explorer++ 的 `ListViewTest.ItemPosition` 因此失败。

## 3. 原因

- **边距算了两次（两个版本都有）。** 左边距 `REPORT_MARGINX` 是 2 像素。计算这一行的起点时加了一次（第 2303 行），计算图标矩形时又加了一次（第 2430 行）。命中测试先减去起点（第 7734 行），再和图标矩形比较（第 7783 行），合起来差 4 像素。
  Wine 返回的文字矩形左边是第 2 像素，但点第 2、3 像素却点不中，自己前后也不一致。
- **v6 的规则不同。** Windows 的 v6 控件左边距是 4 像素，并且整个边距都算点中。Wine 对两个版本用同一套数值。

## 4. 修复方案

- 先修两个版本共有的问题：命中测试时，点的坐标和矩形用同一个起点，边距只算一次。
- 再处理 v6：边距改为 4 像素，边距以内算点中这一行。
- 这两个计算函数也用于绘制和 `LVM_GETITEMRECT`，尽量只改命中测试；要改边距时，绘制也要一起核对。
- 建议在 `dlls/comctl32/tests/listview.c` 的 `test_hittest` 里加左边 0–6 像素的检查，v5 和 v6 分开写。

## 5. 相关的 Wine bug 报告

没有找到（搜索过 `LVM_HITTEST`）。
