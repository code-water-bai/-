// ============================================================
// 小区物业管理系统前端逻辑
// 使用普通 JavaScript，不依赖第三方框架。
// 页面通过 fetch 调用 C++ 本地服务接口，实现鼠标和键盘交互。
// ============================================================

const state = {
    session: null,
    page: 'dashboard',
    search: '',
    dashboard: null,
    community: null,
    roomTypes: [],
    residents: [],
    parking: [],
    repairs: [],
    complaints: [],
    fees: [],
    bills: []
};

const pageMeta = {
    dashboard: { eyebrow: 'OVERVIEW', title: '数据概览', search: false },
    community: { eyebrow: 'COMMUNITY & LAYOUT', title: '小区房型', search: false },
    residents: { eyebrow: 'RESIDENT DIRECTORY', title: '住户档案', search: true },
    parking: { eyebrow: 'PARKING SPACES', title: '停车车位', search: true },
    repairs: { eyebrow: 'MAINTENANCE ORDERS', title: '报修工单', search: false },
    complaints: { eyebrow: 'SERVICE FEEDBACK', title: '投诉服务', search: false },
    fees: { eyebrow: 'PROPERTY FINANCE', title: '收费中心', search: false }
};

const mainNav = document.getElementById('mainNav');
const pageContainer = document.getElementById('pageContainer');
const loginView = document.getElementById('loginView');
const appView = document.getElementById('appView');
const loginForm = document.getElementById('loginForm');
const loginButton = document.getElementById('loginButton');
const registerForm = document.getElementById('registerForm');
const registerButton = document.getElementById('registerButton');
const loginExtras = document.getElementById('loginExtras');
const modalRoot = document.getElementById('modalRoot');
const toastRoot = document.getElementById('toastRoot');
const globalSearch = document.getElementById('globalSearch');
const globalSearchWrap = document.getElementById('globalSearchWrap');

let searchTimer = null; // 搜索输入防抖计时器
let registerOptionsLoaded = false; // 注册房型是否已经加载

// 住户档案页的筛选、排序与分页状态。
const residentView = {
    roomType: '',       // 房型编号筛选，空串表示全部
    arrears: 'all',     // all / owing / clear
    sortKey: 'residentId', // residentId / name / arrearsAmount
    sortDir: 'asc',     // asc / desc
    page: 1,            // 当前页码
    pageSize: 20        // 每页条数
};

// 调用后端 API。
// path 为接口路径，data 存在时使用 POST 表单提交。
async function api(path, data = null) {
    const options = { method: data ? 'POST' : 'GET' };
    if (data) {
        const body = new URLSearchParams();
        Object.entries(data).forEach(([key, value]) => body.append(key, value ?? ''));
        options.headers = { 'Content-Type': 'application/x-www-form-urlencoded;charset=UTF-8' };
        options.body = body.toString();
    }
    const response = await fetch(path, options);
    let payload = null;
    try {
        payload = await response.json();
    } catch (error) {
        throw new Error('服务器返回了无法解析的数据');
    }
    if (!response.ok || payload.ok === false) {
        throw new Error(payload.message || '操作失败');
    }
    return payload;
}

// 防止用户输入被直接当作 HTML 执行。
function escapeHtml(value) {
    return String(value ?? '').replace(/[&<>"']/g, character => ({
        '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;'
    })[character]);
}

function money(value) {
    return Number(value || 0).toFixed(2);
}

function roleText(role) {
    return role === 'ADMIN' ? '超级管理员' : '普通住户';
}

function statusBadge(status) {
    const map = {
        '待处理': 'badge-pending',
        '处理中': 'badge-progress',
        '已完成': 'badge-done',
        '待缴费': 'badge-pending',
        '已缴费': 'badge-done',
        '已受理待派单': 'badge-pending',
        '已受理待跟进': 'badge-pending',
        '已派单师傅上门中': 'badge-progress',
        '现场维修处理中': 'badge-progress',
        '维修完成待确认': 'badge-review',
        '已分派专人核实': 'badge-progress',
        '核实中待反馈': 'badge-progress',
        '处理完成待确认': 'badge-review',
        '已结案': 'badge-done'
    };
    return `<span class="badge ${map[status] || 'badge-neutral'}">${escapeHtml(status || '未知')}</span>`;
}

// 报修五级流程节点，按推进顺序排列；用于详情时间线展示。
const REPAIR_STAGES = [
    { status: '已受理待派单', time: 'acceptTime', label: '物业已受理' },
    { status: '已派单师傅上门中', time: 'assignTime', label: '已派单上门' },
    { status: '现场维修处理中', time: 'onSiteTime', label: '现场维修中' },
    { status: '维修完成待确认', time: 'finishTime', label: '维修完成待确认' },
    { status: '已结案', time: 'closeTime', label: '工单已结案' }
];

// 投诉五级流程节点，按推进顺序排列；与报修流程相互独立。
const COMPLAINT_STAGES = [
    { status: '已受理待跟进', time: 'acceptTime', label: '物业已受理' },
    { status: '已分派专人核实', time: 'assignTime', label: '已分派专人核实' },
    { status: '核实中待反馈', time: 'verifyTime', label: '核实中待反馈' },
    { status: '处理完成待确认', time: 'resolveTime', label: '处理完成待确认' },
    { status: '已结案', time: 'closeTime', label: '投诉已结案' }
];

// 生成工单流程时间线：已到达的节点显示时间，当前节点高亮。
function timelineHtml(record, stages) {
    const stageIndex = stages.findIndex(stage => stage.status === record.status);
    return stages.map((stage, index) => {
        const reached = Boolean(record[stage.time]);
        const current = index === stageIndex;
        const cls = current ? 'timeline-item current' : (reached ? 'timeline-item done' : 'timeline-item');
        const mark = current ? '●' : (reached ? '✓' : '○');
        const time = reached ? escapeHtml(record[stage.time]) : '—';
        return `<li class="${cls}"><span class="timeline-mark">${mark}</span><span class="timeline-label">${stage.label}</span><span class="timeline-time">${time}</span></li>`;
    }).join('');
}

function todayText() {
    return new Intl.DateTimeFormat('zh-CN', { month: 'long', day: 'numeric', weekday: 'short' }).format(new Date());
}

function toast(message, type = 'success') {
    const item = document.createElement('div');
    item.className = `toast ${type}`;
    item.textContent = message;
    toastRoot.appendChild(item);
    setTimeout(() => item.remove(), 3200);
}

function setStatus(message) {
    document.getElementById('statusMessage').textContent = message;
}

function loadingHtml() {
    return '<div class="loading">正在读取本地数据...</div>';
}

function emptyTable(message = '暂无数据') {
    return `<div class="table-empty"><strong>${escapeHtml(message)}</strong><span>可尝试刷新页面或执行新增操作。</span></div>`;
}

// 通用弹窗。onSubmit 返回 Promise，成功后自动关闭。
function openModal({ title, subtitle = '', body, submitText = '保存', danger = false, onSubmit }) {
    modalRoot.innerHTML = `
        <div class="modal-backdrop" data-modal-close>
            <div class="modal-card" role="dialog" aria-modal="true" aria-labelledby="modalTitle">
                <div class="modal-head">
                    <div><h3 id="modalTitle">${escapeHtml(title)}</h3>${subtitle ? `<p>${escapeHtml(subtitle)}</p>` : ''}</div>
                    <button class="modal-close" type="button" data-modal-close>×</button>
                </div>
                <form id="modalForm">
                    ${body}
                    <div class="modal-actions">
                        <button class="secondary-btn" type="button" data-modal-close>取消</button>
                        <button class="${danger ? 'danger-btn' : 'primary-btn'}" type="submit">${escapeHtml(submitText)}</button>
                    </div>
                </form>
            </div>
        </div>`;
    const form = document.getElementById('modalForm');
    form.addEventListener('submit', async event => {
        event.preventDefault();
        const submit = form.querySelector('button[type="submit"]');
        submit.disabled = true;
        try {
            const data = Object.fromEntries(new FormData(form).entries());
            await onSubmit(data);
            closeModal();
        } catch (error) {
            toast(error.message, 'error');
            submit.disabled = false;
        }
    });
    modalRoot.querySelectorAll('[data-modal-close]').forEach(element => {
        element.addEventListener('click', event => {
            if (event.target === element || element.classList.contains('modal-close') || element.tagName === 'BUTTON') {
                closeModal();
            }
        });
    });
    setTimeout(() => form.querySelector('input, select, textarea')?.focus(), 60);
}

function closeModal() {
    modalRoot.innerHTML = '';
}

// 自定义确认弹窗，保持与系统界面一致。
function openConfirm({ title, message, confirmText = '确认删除', onConfirm }) {
    modalRoot.innerHTML = `
        <div class="modal-backdrop" data-confirm-close>
            <div class="modal-card" role="dialog" aria-modal="true">
                <div class="modal-head">
                    <div><h3>${escapeHtml(title)}</h3><p>${escapeHtml(message)}</p></div>
                    <button class="modal-close" type="button" data-confirm-close>×</button>
                </div>
                <div class="modal-actions">
                    <button class="secondary-btn" type="button" data-confirm-close>取消</button>
                    <button class="danger-btn" id="confirmButton" type="button">${escapeHtml(confirmText)}</button>
                </div>
            </div>
        </div>`;
    modalRoot.querySelectorAll('[data-confirm-close]').forEach(element => {
        element.addEventListener('click', event => {
            if (event.target === element || element.classList.contains('modal-close') || element.tagName === 'BUTTON') {
                closeModal();
            }
        });
    });
    document.getElementById('confirmButton').addEventListener('click', async event => {
        event.currentTarget.disabled = true;
        try {
            await onConfirm();
            closeModal();
        } catch (error) {
            toast(error.message, 'error');
            event.currentTarget.disabled = false;
        }
    });
}

// 登录表单。
loginForm.addEventListener('submit', async event => {
    event.preventDefault();
    loginButton.disabled = true;
    try {
        const data = Object.fromEntries(new FormData(loginForm).entries());
        await api('/api/login', data);
        const session = await api('/api/session');
        state.session = session;
        showApp();
        toast('登录成功');
    } catch (error) {
        toast(error.message, 'error');
    } finally {
        loginButton.disabled = false;
    }
});

document.querySelectorAll('.demo-chip').forEach(button => {
    button.addEventListener('click', () => {
        document.getElementById('loginName').value = button.dataset.account;
        document.getElementById('password').value = button.dataset.password;
        document.getElementById('password').focus();
    });
});

// 切换登录与注册表单。
async function switchAuthView(view) {
    const isRegister = view === 'register';
    document.querySelectorAll('.auth-tab').forEach(tab => {
        tab.classList.toggle('active', tab.dataset.authView === view);
    });
    loginForm.classList.toggle('hidden', isRegister);
    registerForm.classList.toggle('hidden', !isRegister);
    loginExtras.classList.toggle('hidden', isRegister);
    document.getElementById('authEyebrow').textContent = isRegister ? 'CREATE ACCOUNT' : 'WELCOME BACK';
    document.getElementById('authTitle').textContent = isRegister ? '注册住户账号' : '登录物业管理系统';
    document.getElementById('authSubtitle').textContent = isRegister
        ? '填写住户资料后即可创建普通住户账号'
        : '使用管理员或住户账号进入你的工作台';
    if (isRegister) {
        await loadRegisterOptions();
    }
}

// 注册页需要公开的房型列表，首次进入注册页时加载。
async function loadRegisterOptions() {
    if (registerOptionsLoaded) return;
    const select = document.getElementById('registerRoomType');
    try {
        const data = await api('/api/register/options');
        state.roomTypes = data.roomTypes;
        select.innerHTML = '<option value="">请选择房型</option>' + data.roomTypes.map(item =>
            `<option value="${escapeHtml(item.roomTypeId)}">${escapeHtml(item.roomTypeId)} · ${escapeHtml(item.typeName)} · ${money(item.buildingArea)} 平方米</option>`
        ).join('');
        registerOptionsLoaded = true;
    } catch (error) {
        select.innerHTML = '<option value="">房型加载失败</option>';
        toast(error.message, 'error');
    }
}

document.querySelectorAll('.auth-tab').forEach(tab => {
    tab.addEventListener('click', () => switchAuthView(tab.dataset.authView));
});

// 住户自主注册，成功后自动登录。
registerForm.addEventListener('submit', async event => {
    event.preventDefault();
    const data = Object.fromEntries(new FormData(registerForm).entries());
    if (data.password !== data.confirmPassword) {
        toast('两次输入的密码不一致', 'error');
        return;
    }
    registerButton.disabled = true;
    try {
        const result = await api('/api/register', data);
        const session = await api('/api/session');
        state.session = session;
        showApp();
        toast(`注册成功，住户编号为 ${result.residentId}`);
    } catch (error) {
        toast(error.message, 'error');
    } finally {
        registerButton.disabled = false;
    }
});

// 显示主应用。
function showApp() {
    loginView.classList.add('hidden');
    appView.classList.remove('hidden');
    document.getElementById('userName').textContent = state.session?.loginName || '用户';
    document.getElementById('userRole').textContent = roleText(state.session?.role);
    document.getElementById('userAvatar').textContent = state.session?.role === 'ADMIN' ? '管' : '住';
    navigate('dashboard');
}

// 返回登录页。
function showLogin() {
    appView.classList.add('hidden');
    loginView.classList.remove('hidden');
    state.session = null;
    state.search = '';
    globalSearch.value = '';
    closeModal();
    switchAuthView('login');
}

// 切换页面。
async function navigate(page) {
    if (!pageMeta[page]) return;
    state.page = page;
    state.search = '';
    const meta = pageMeta[page];
    document.getElementById('pageEyebrow').textContent = meta.eyebrow;
    document.getElementById('pageTitle').textContent = meta.title;
    globalSearchWrap.classList.toggle('hidden', !meta.search);
    globalSearch.value = '';
    mainNav.querySelectorAll('.nav-item').forEach(item => {
        item.classList.toggle('active', item.dataset.page === page);
    });
    await loadCurrentPage();
}

// 按当前页面重新读取数据。
async function loadCurrentPage() {
    pageContainer.innerHTML = loadingHtml();
    setStatus('正在读取数据...');
    try {
        switch (state.page) {
        case 'dashboard':
            state.dashboard = await api('/api/dashboard');
            state.roomTypes = state.dashboard.roomTypes;
            renderDashboard();
            break;
        case 'community':
            await loadCommunityPage();
            break;
        case 'residents':
            await loadResidentsPage();
            break;
        case 'parking':
            await loadParkingPage();
            break;
        case 'repairs':
            await loadRepairsPage();
            break;
        case 'complaints':
            await loadComplaintsPage();
            break;
        case 'fees':
            await loadFeesPage();
            break;
        }
        pageContainer.querySelector('.page-enter')?.classList.add('page-enter');
        setStatus(`数据已更新 · ${new Date().toLocaleTimeString('zh-CN')}`);
    } catch (error) {
        pageContainer.innerHTML = `<div class="panel"><div class="table-empty"><strong>读取失败</strong><span>${escapeHtml(error.message)}</span></div></div>`;
        setStatus('数据读取失败');
        if (error.message.includes('登录')) showLogin();
    }
}

mainNav.addEventListener('click', event => {
    const button = event.target.closest('.nav-item');
    if (button) navigate(button.dataset.page);
});

document.getElementById('refreshButton').addEventListener('click', loadCurrentPage);

document.getElementById('logoutButton').addEventListener('click', async () => {
    try {
        await api('/api/logout', {});
    } catch (error) {
        // 即使接口失败也回到登录页。
    }
    showLogin();
    toast('已退出登录');
});

// 修改当前登录账号密码。
document.getElementById('passwordButton').addEventListener('click', () => {
    openModal({
        title: '修改登录密码',
        subtitle: `当前账号：${state.session?.loginName || ''}`,
        body: `<div class="form-grid">
            <div class="form-group full"><label>旧密码</label><input name="oldPassword" type="password" required></div>
            <div class="form-group"><label>新密码</label><input name="newPassword" type="password" minlength="6" required></div>
            <div class="form-group"><label>确认新密码</label><input name="confirmPassword" type="password" minlength="6" required></div>
        </div>`,
        submitText: '确认修改',
        async onSubmit(data) {
            if (data.newPassword !== data.confirmPassword) {
                throw new Error('两次输入的新密码不一致');
            }
            await api('/api/change-password', data);
            toast('密码修改成功');
        }
    });
});

globalSearch.addEventListener('input', () => {
    state.search = globalSearch.value.trim();
    clearTimeout(searchTimer);
    searchTimer = setTimeout(async () => {
        if (state.page === 'residents') await loadResidentsPage();
        if (state.page === 'parking') await loadParkingPage();
    }, 260);
});// ==================== 数据概览 ====================
function renderDashboard() {
    const data = state.dashboard;
    const stats = data.stats;
    const maxRoomCount = Math.max(1, ...data.roomTypes.map(item => item.residentCount));
    const parkingPercent = stats.parkingTotal ? Math.round(stats.parkingOccupied / stats.parkingTotal * 100) : 0;
    const roleGreeting = state.session.role === 'ADMIN' ? '管理员工作台' : '我的社区服务台';
    const roomBars = data.roomTypes.map(item => `
        <div class="bar-row">
            <span class="bar-label">${escapeHtml(item.typeName)}</span>
            <div class="bar-track"><div class="bar-fill" style="--bar-width:${Math.max(5, item.residentCount / maxRoomCount * 100)}%"></div></div>
            <span class="bar-value">${item.residentCount} 户</span>
        </div>`).join('');
    const arrearsRows = data.arrears.length ? data.arrears.map((item, index) => `
        <tr>
            <td><span class="badge badge-neutral">${index + 1}</span></td>
            <td class="strong">${escapeHtml(item.residentId)}</td>
            <td>${escapeHtml(item.name)}</td>
            <td>${escapeHtml(item.address)}</td>
            <td class="money danger">¥ ${money(item.arrearsAmount)}</td>
        </tr>`).join('') : `<tr><td colspan="5">${emptyTable('目前没有欠费住户')}</td></tr>`;

    pageContainer.innerHTML = `
        <div class="page-enter">
            <section class="hero-card">
                <div class="hero-copy">
                    <p class="eyebrow">${roleGreeting}</p>
                    <h2>${escapeHtml(data.community.name)}，<span>运行状态良好</span></h2>
                    <p>房屋、住户、车位与服务工单已同步到本地数据仓库。你可以点击导航或使用 Alt + 数字快速切换模块。</p>
                </div>
                <div class="hero-actions">
                    <button class="primary-btn" data-action="navigate" data-page="repairs">＋ 新建报修</button>
                    <button class="secondary-btn" data-action="navigate" data-page="fees">查看收费</button>
                </div>
                <div class="hero-date"><strong>${new Date().getDate()}</strong><span>${todayText()}</span></div>
            </section>

            <div class="stats-grid">
                <article class="stat-card">
                    <div class="stat-icon teal-bg">住</div>
                    <div class="label">登记住户</div>
                    <div class="value">${stats.residents}<small> 人</small></div>
                    <div class="trend">登录账号 ${stats.accounts} 个 · 房型 ${stats.roomTypes} 种</div>
                    <div class="spark"></div>
                </article>
                <article class="stat-card">
                    <div class="stat-icon blue-bg">P</div>
                    <div class="label">已分配车位</div>
                    <div class="value">${stats.parkingOccupied}<small> / ${stats.parkingTotal}</small></div>
                    <div class="trend">车位使用率 ${parkingPercent}%</div>
                    <div class="spark"></div>
                </article>
                <article class="stat-card">
                    <div class="stat-icon red-bg">¥</div>
                    <div class="label">欠费总额</div>
                    <div class="value">${money(stats.totalArrears)}<small> 元</small></div>
                    <div class="trend">${stats.arrearsResidents} 名住户欠费 · ${stats.pendingBills || 0} 张待缴账单</div>
                    <div class="spark"></div>
                </article>
                <article class="stat-card">
                    <div class="stat-icon amber-bg">!</div>
                    <div class="label">待处理服务</div>
                    <div class="value">${stats.openRepairs + stats.openComplaints}<small> 单</small></div>
                    <div class="trend">报修 ${stats.openRepairs} · 投诉 ${stats.openComplaints}</div>
                    <div class="spark"></div>
                </article>
            </div>

            <div class="content-grid">
                <section class="panel">
                    <div class="panel-head">
                        <div><h3>房型入住分布</h3><p>按房型统计当前登记住户数量</p></div>
                        <button class="panel-link" data-action="navigate" data-page="community">查看详情 →</button>
                    </div>
                    <div class="bar-chart">${roomBars || emptyTable('暂无房型数据')}</div>
                </section>
                <section class="panel">
                    <div class="panel-head">
                        <div><h3>车位使用率</h3><p>已分配车位与空闲车位对比</p></div>
                        <button class="panel-link" data-action="navigate" data-page="parking">查询车位 →</button>
                    </div>
                    <div class="donut-wrap">
                        <div class="donut" style="--donut:${parkingPercent * 3.6}deg">
                            <div class="donut-center"><strong>${parkingPercent}%</strong><span>使用中</span></div>
                        </div>
                        <div class="legend">
                            <div class="legend-item"><i class="legend-dot"></i>已分配 ${stats.parkingOccupied} 个</div>
                            <div class="legend-item"><i class="legend-dot gray"></i>空闲 ${stats.parkingTotal - stats.parkingOccupied} 个</div>
                            <div class="legend-item"><i class="legend-dot"></i>预付款 ¥${money(stats.totalPrepaid)}</div>
                        </div>
                    </div>
                </section>
            </div>

            <section class="panel table-panel">
                <div class="panel-head">
                    <div><h3>欠费金额排行</h3><p>按欠费金额从高到低显示前 10 名</p></div>
                    <button class="panel-link" data-action="navigate" data-page="fees">进入收费中心 →</button>
                </div>
                <div class="table-wrap">
                    <table class="data-table">
                        <thead><tr><th>排名</th><th>住户编号</th><th>姓名</th><th>联系地址</th><th>欠费金额</th></tr></thead>
                        <tbody>${arrearsRows}</tbody>
                    </table>
                </div>
            </section>
        </div>`;
}

// ==================== 小区与房型 ====================
async function loadCommunityPage() {
    const [communityData, roomData] = await Promise.all([api('/api/community'), api('/api/roomtypes')]);
    state.roomTypes = roomData.items;
    state.community = communityData.community;
    renderCommunity(communityData.community);
}

function renderCommunity(community) {
    const isAdmin = state.session.role === 'ADMIN';
    const maxResidents = Math.max(1, ...state.roomTypes.map(item => item.residentCount));
    const roomCards = state.roomTypes.map(item => `
        <article class="room-card">
            <div class="room-card-head">
                <div><span class="code">${escapeHtml(item.roomTypeId)}</span><h4>${escapeHtml(item.typeName)}</h4></div>
                ${isAdmin ? `<button class="danger-btn" data-action="delete-roomtype" data-id="${escapeHtml(item.roomTypeId)}">删除</button>` : ''}
            </div>
            <p class="area">单套建筑面积 ${money(item.buildingArea)} 平方米</p>
            <div class="occupancy"><strong>${item.residentCount} 户</strong><span>登记入住</span></div>
            <div class="mini-progress"><i style="width:${Math.max(6, item.residentCount / maxResidents * 100)}%"></i></div>
            ${isAdmin ? `<div class="fee-actions"><button class="ghost-btn" data-action="edit-roomtype" data-id="${escapeHtml(item.roomTypeId)}" data-name="${escapeHtml(item.typeName)}" data-area="${item.buildingArea}">编辑房型</button></div>` : ''}
        </article>`).join('');

    pageContainer.innerHTML = `
        <div class="page-enter">
            <section class="hero-card">
                <div class="hero-copy">
                    <p class="eyebrow">COMMUNITY PROFILE</p>
                    <h2>${escapeHtml(community.name)}</h2>
                    <p>${escapeHtml(community.address)} · ${community.buildingCount} 栋楼宇 · 总建筑面积 ${money(community.totalArea)} 平方米</p>
                </div>
                <div class="hero-actions">${isAdmin ? '<button class="primary-btn" data-action="edit-community">编辑小区资料</button>' : ''}</div>
            </section>

            <div class="info-grid" style="margin-top:18px">
                <div class="info-card"><span>小区名称</span><strong>${escapeHtml(community.name)}</strong></div>
                <div class="info-card"><span>楼宇总数</span><strong>${community.buildingCount} 栋</strong></div>
                <div class="info-card"><span>房型种类</span><strong>${state.roomTypes.length} 种</strong></div>
                <div class="info-card"><span>总建筑面积</span><strong>${money(community.totalArea)} ㎡</strong></div>
            </div>

            <div class="toolbar">
                <div class="toolbar-left"><h3 style="margin:0;font-size:17px">房型资料与入住统计</h3></div>
                <div class="toolbar-right">${isAdmin ? '<button class="primary-btn" data-action="add-roomtype">＋ 新增房型</button>' : ''}</div>
            </div>
            <div class="room-card-grid">${roomCards || emptyTable('暂无房型资料')}</div>
        </div>`;
}

// ==================== 住户档案 ====================
async function loadResidentsPage() {
    const query = state.search ? `?query=${encodeURIComponent(state.search)}` : '';
    if (state.session.role === 'ADMIN' && state.roomTypes.length === 0) {
        const roomData = await api('/api/roomtypes');
        state.roomTypes = roomData.items;
    }
    const data = await api('/api/residents' + query);
    state.residents = data.items;
    renderResidents();
}

function renderResidents() {
    const isAdmin = state.session.role === 'ADMIN';
    const all = state.residents;

    // 统计卡：基于当前列表计算，搜索或筛选后随之更新。
    const owingCount = all.filter(item => Number(item.arrearsAmount) > 0).length;
    const totalPrepaid = all.reduce((sum, item) => sum + Number(item.prepaidAmount || 0), 0);
    const totalArrears = all.reduce((sum, item) => sum + Number(item.arrearsAmount || 0), 0);

    // 筛选：房型 + 欠费状态。
    let filtered = all.filter(item => {
        if (residentView.roomType && item.roomTypeId !== residentView.roomType) return false;
        if (residentView.arrears === 'owing' && Number(item.arrearsAmount) <= 0) return false;
        if (residentView.arrears === 'clear' && Number(item.arrearsAmount) > 0) return false;
        return true;
    });

    // 排序：编号 / 姓名 / 欠费，升序或降序。
    const key = residentView.sortKey;
    const dir = residentView.sortDir === 'asc' ? 1 : -1;
    filtered = [...filtered].sort((a, b) => {
        const left = key === 'arrearsAmount' ? Number(a[key] || 0) : String(a[key] || '');
        const right = key === 'arrearsAmount' ? Number(b[key] || 0) : String(b[key] || '');
        if (left < right) return -1 * dir;
        if (left > right) return 1 * dir;
        return 0;
    });

    // 分页：每页固定条数，页码越界时回退到最后一页。
    const totalPages = Math.max(1, Math.ceil(filtered.length / residentView.pageSize));
    if (residentView.page > totalPages) residentView.page = totalPages;
    const start = (residentView.page - 1) * residentView.pageSize;
    const pageItems = filtered.slice(start, start + residentView.pageSize);

    // 表头排序标记：当前排序列显示箭头。
    const sortMark = column => residentView.sortKey === column
        ? (residentView.sortDir === 'asc' ? ' ↑' : ' ↓') : '';

    const rows = pageItems.length ? pageItems.map(item => {
        const owing = Number(item.arrearsAmount) > 0;
        return `
        <tr>
            <td class="strong"><button class="link-btn" data-action="view-resident" data-id="${escapeHtml(item.residentId)}">${escapeHtml(item.residentId)}</button></td>
            <td>${escapeHtml(item.name)}</td>
            <td>${escapeHtml(item.phone)}</td>
            <td>${escapeHtml(item.address)}</td>
            <td>${escapeHtml(item.roomTypeName || item.roomTypeId)}</td>
            <td class="money">¥ ${money(item.prepaidAmount)}</td>
            <td class="money ${owing ? 'danger' : ''}">¥ ${money(item.arrearsAmount)}</td>
            <td>${item.parkingId ? `<span class="badge badge-neutral" title="${escapeHtml(item.parkingLocation || '')}">${escapeHtml(item.parkingId)}</span>` : '<span class="badge">无</span>'}</td>
            <td>
                <div class="actions">
                    <button class="ghost-btn" data-action="view-resident" data-id="${escapeHtml(item.residentId)}">详情</button>
                    <button class="ghost-btn" data-action="edit-resident" data-id="${escapeHtml(item.residentId)}">编辑</button>
                    ${isAdmin ? `<button class="danger-btn" data-action="delete-resident" data-id="${escapeHtml(item.residentId)}">删除</button>` : ''}
                </div>
            </td>
        </tr>`;
    }).join('') : `<tr><td colspan="9">${emptyTable(state.search ? '没有找到匹配住户' : '没有符合筛选条件的住户')}</td></tr>`;

    // 房型下拉选项。
    const roomOptions = ['<option value="">全部房型</option>']
        .concat(state.roomTypes.map(room => `<option value="${escapeHtml(room.roomTypeId)}" ${residentView.roomType === room.roomTypeId ? 'selected' : ''}>${escapeHtml(room.typeName)}</option>`))
        .join('');

    // 分页按钮。
    const pageButtons = Array.from({ length: totalPages }, (_, index) => index + 1)
        .map(number => `<button class="page-btn ${number === residentView.page ? 'active' : ''}" data-action="resident-page" data-page-num="${number}">${number}</button>`)
        .join('');

    pageContainer.innerHTML = `
        <div class="page-enter">
            <p class="page-intro">${isAdmin ? '管理员可查询、增加、修改和删除住户资料。点击编号或“详情”查看完整住户档案与关联业务。' : '这里只显示当前登录住户的个人资料。你可以修改姓名、电话和联系地址。'}</p>

            <div class="stats-grid" style="margin-top:0">
                <div class="stat-card"><div class="stat-icon teal-bg">住</div><div class="label">当前住户</div><div class="value">${all.length}<small> 人</small></div><div class="trend">筛选后 ${filtered.length} 人</div></div>
                <div class="stat-card"><div class="stat-icon red-bg">¥</div><div class="label">欠费住户</div><div class="value">${owingCount}<small> 人</small></div><div class="trend">欠费合计 ¥ ${money(totalArrears)}</div></div>
                <div class="stat-card"><div class="stat-icon blue-bg">储</div><div class="label">预付款合计</div><div class="value">${money(totalPrepaid)}<small> 元</small></div><div class="trend">当前列表累计</div></div>
                <div class="stat-card"><div class="stat-icon amber-bg">P</div><div class="label">已配车位</div><div class="value">${all.filter(item => item.parkingId).length}<small> 个</small></div><div class="trend">当前列表统计</div></div>
            </div>

            <div class="toolbar">
                <div class="toolbar-left">
                    <span class="badge badge-neutral">共 ${filtered.length} 条记录</span>
                    <label class="field-label" for="residentRoomFilter" style="margin:0">房型</label>
                    <select id="residentRoomFilter" class="filter-select">${roomOptions}</select>
                    <label class="field-label" for="residentArrearsFilter" style="margin:0">欠费</label>
                    <select id="residentArrearsFilter" class="filter-select">
                        <option value="all" ${residentView.arrears === 'all' ? 'selected' : ''}>全部</option>
                        <option value="owing" ${residentView.arrears === 'owing' ? 'selected' : ''}>仅欠费</option>
                        <option value="clear" ${residentView.arrears === 'clear' ? 'selected' : ''}>无欠费</option>
                    </select>
                </div>
                <div class="toolbar-right">${isAdmin ? '<button class="primary-btn" data-action="add-resident">＋ 新增住户</button>' : ''}</div>
            </div>

            <section class="panel">
                <div class="table-wrap">
                    <table class="data-table">
                        <thead><tr>
                            <th><button class="sort-btn" data-action="resident-sort" data-key="residentId">住户编号${sortMark('residentId')}</button></th>
                            <th><button class="sort-btn" data-action="resident-sort" data-key="name">姓名${sortMark('name')}</button></th>
                            <th>联系电话</th><th>联系地址</th><th>房型</th><th>预付款</th>
                            <th><button class="sort-btn" data-action="resident-sort" data-key="arrearsAmount">欠费${sortMark('arrearsAmount')}</button></th>
                            <th>车位</th><th>操作</th>
                        </tr></thead>
                        <tbody>${rows}</tbody>
                    </table>
                </div>
                <div class="pagination">
                    <span class="pagination-info">第 ${residentView.page} / ${totalPages} 页 · 每页 ${residentView.pageSize} 条</span>
                    <div class="pagination-buttons">${pageButtons}</div>
                </div>
            </section>
        </div>`;

    // 筛选下拉变化后重新渲染（保留筛选状态）。
    document.getElementById('residentRoomFilter').addEventListener('change', event => {
        residentView.roomType = event.target.value;
        residentView.page = 1;
        renderResidents();
    });
    document.getElementById('residentArrearsFilter').addEventListener('change', event => {
        residentView.arrears = event.target.value;
        residentView.page = 1;
        renderResidents();
    });
}

// 打开住户详情弹窗，集中展示基本资料与关联业务概况。
function openResidentDetail(resident) {
    const owing = Number(resident.arrearsAmount) > 0;
    const cards = `
        <div class="detail-grid">
            <div class="detail-item"><span>住户编号</span><strong>${escapeHtml(resident.residentId)}</strong></div>
            <div class="detail-item"><span>姓名</span><strong>${escapeHtml(resident.name)}</strong></div>
            <div class="detail-item"><span>联系电话</span><strong>${escapeHtml(resident.phone)}</strong></div>
            <div class="detail-item"><span>联系地址</span><strong>${escapeHtml(resident.address)}</strong></div>
            <div class="detail-item"><span>房型</span><strong>${escapeHtml(resident.roomTypeName || resident.roomTypeId || '-')}</strong></div>
            <div class="detail-item"><span>预付款</span><strong>¥ ${money(resident.prepaidAmount)}</strong></div>
            <div class="detail-item"><span>欠费金额</span><strong class="${owing ? 'text-danger' : ''}">¥ ${money(resident.arrearsAmount)}</strong></div>
            <div class="detail-item"><span>待缴账单</span><strong>${resident.pendingBills || 0} 张 · ¥ ${money(resident.pendingBillAmount)}</strong></div>
        </div>
        <div class="detail-section">
            <h4>车位信息</h4>
            <p>${resident.parkingId
                ? `已分配 <b>${escapeHtml(resident.parkingId)}</b>（${escapeHtml(resident.parkingLocation || '-')}），月费 ¥ ${money(resident.parkingMonthlyFee)}`
                : '尚未分配车位'}</p>
        </div>
        <div class="detail-section">
            <h4>服务与工单</h4>
            <p>报修 ${resident.repairCount || 0} 单（未完成 ${resident.openRepairs || 0}） · 投诉 ${resident.complaintCount || 0} 单（未完成 ${resident.openComplaints || 0}）</p>
        </div>`;

    openModal({
        title: `${resident.name} · 住户档案`,
        subtitle: resident.residentId,
        body: cards,
        submitText: '关闭',
        onSubmit: () => {}
    });
}// ==================== 停车车位 ====================
async function loadParkingPage() {
    const query = state.search ? `?residentId=${encodeURIComponent(state.search)}` : '';
    const data = await api('/api/parking' + query);
    state.parking = data.items;
    renderParking();
}

function renderParking() {
    const isAdmin = state.session.role === 'ADMIN';
    const rows = state.parking.length ? state.parking.map(item => `
        <tr>
            <td class="strong">${escapeHtml(item.parkingId)}</td>
            <td>${item.residentId ? escapeHtml(item.residentId) : '<span class="badge badge-neutral">空闲</span>'}</td>
            <td>${escapeHtml(item.residentName || '-')}</td>
            <td>${escapeHtml(item.location)}</td>
            <td class="money">¥ ${money(item.monthlyFee)}</td>
            <td>${isAdmin ? `<button class="ghost-btn" data-action="assign-parking" data-id="${escapeHtml(item.parkingId)}" data-resident="${escapeHtml(item.residentId)}">分配 / 释放</button>` : '<span class="badge badge-done">正常</span>'}</td>
        </tr>`).join('') : `<tr><td colspan="6">${emptyTable(state.search ? '没有找到该住户的车位' : '暂无车位数据')}</td></tr>`;

    pageContainer.innerHTML = `
        <div class="page-enter">
            <p class="page-intro">${isAdmin ? '管理员可以查看所有车位，并分配或释放车位。分配时输入住户编号；输入 - 表示释放。' : '这里显示当前登录住户名下的车位信息。'}</p>
            <div class="toolbar">
                <div class="toolbar-left"><span class="badge badge-neutral">共 ${state.parking.length} 个车位</span></div>
            </div>
            <section class="panel">
                <div class="table-wrap">
                    <table class="data-table">
                        <thead><tr><th>车位编号</th><th>住户编号</th><th>住户姓名</th><th>车位位置</th><th>月费</th><th>操作</th></tr></thead>
                        <tbody>${rows}</tbody>
                    </table>
                </div>
            </section>
        </div>`;
}

// ==================== 报修工单 ====================
async function loadRepairsPage() {
    const data = await api('/api/repairs' + (state.session.role === 'ADMIN' ? '?scope=all' : ''));
    state.repairs = data.items;
    renderRepairs();
}

function renderRepairs() {
    const isAdmin = state.session.role === 'ADMIN';
    // 统计卡按五级流程统计，同时兼容历史三级状态。
    const count = statusList => state.repairs.filter(item => statusList.includes(item.status)).length;
    const accepted = count(['已受理待派单', '待处理']);
    const assigned = count(['已派单师傅上门中', '处理中']);
    const onSite = count(['现场维修处理中']);
    const finishing = count(['维修完成待确认']);
    const closed = count(['已结案', '已完成']);
    const rows = state.repairs.length ? state.repairs.map(item => `
        <tr>
            <td class="strong"><button class="link-btn" data-action="view-repair" data-id="${item.repairId}">#${item.repairId}</button></td>
            <td>${escapeHtml(item.residentId)} · ${escapeHtml(item.residentName)}</td>
            <td>${escapeHtml(item.submitDate)}</td>
            <td>${escapeHtml(item.description)}</td>
            <td>${statusBadge(item.status)}</td>
            <td>${item.acceptTime ? escapeHtml(item.acceptTime) : '<span class="muted">—</span>'}</td>
            <td>
                <div class="actions">
                    <button class="ghost-btn" data-action="view-repair" data-id="${item.repairId}">时间线</button>
                    ${isAdmin ? `<button class="ghost-btn" data-action="process-repair" data-id="${item.repairId}" data-status="${escapeHtml(item.status)}" data-reply="${escapeHtml(item.reply)}">处理</button>` : ''}
                </div>
            </td>
        </tr>`).join('') : `<tr><td colspan="7">${emptyTable('暂无报修工单')}</td></tr>`;

    pageContainer.innerHTML = `
        <div class="page-enter">
            <div class="stats-grid stats-grid-5" style="margin-top:0">
                <div class="stat-card"><div class="stat-icon amber-bg">受</div><div class="label">已受理待派单</div><div class="value">${accepted}<small> 单</small></div></div>
                <div class="stat-card"><div class="stat-icon blue-bg">派</div><div class="label">已派单上门</div><div class="value">${assigned}<small> 单</small></div></div>
                <div class="stat-card"><div class="stat-icon blue-bg">修</div><div class="label">现场维修中</div><div class="value">${onSite}<small> 单</small></div></div>
                <div class="stat-card"><div class="stat-icon amber-bg">验</div><div class="label">完成待确认</div><div class="value">${finishing}<small> 单</small></div></div>
                <div class="stat-card"><div class="stat-icon teal-bg">结</div><div class="label">已结案</div><div class="value">${closed}<small> 单</small></div></div>
            </div>
            <div class="toolbar">
                <div class="toolbar-left"><h3 style="margin:0;font-size:17px">住户报修报表</h3><span class="badge badge-neutral">共 ${state.repairs.length} 单</span></div>
                <div class="toolbar-right"><button class="primary-btn" data-action="create-repair">＋ 新建报修</button></div>
            </div>
            <section class="panel">
                <div class="table-wrap">
                    <table class="data-table">
                        <thead><tr><th>工单号</th><th>住户</th><th>日期</th><th>报修内容</th><th>当前状态</th><th>受理时间</th><th>操作</th></tr></thead>
                        <tbody>${rows}</tbody>
                    </table>
                </div>
            </section>
        </div>`;
}

// 打开报修单详情，展示五级流程时间线。
function openRepairDetail(repairId) {
    const record = state.repairs.find(item => item.repairId === repairId);
    if (!record) return;
    const body = `
        <div class="detail-grid">
            <div class="detail-item"><span>工单号</span><strong>#${record.repairId}</strong></div>
            <div class="detail-item"><span>住户</span><strong>${escapeHtml(record.residentName)}（${escapeHtml(record.residentId)}）</strong></div>
            <div class="detail-item"><span>提交日期</span><strong>${escapeHtml(record.submitDate)}</strong></div>
            <div class="detail-item"><span>当前状态</span><strong>${escapeHtml(record.status)}</strong></div>
        </div>
        <div class="detail-section"><h4>报修内容</h4><p>${escapeHtml(record.description)}</p></div>
        <div class="detail-section"><h4>处理说明</h4><p>${escapeHtml(record.reply || '-')}</p></div>
        <div class="detail-section">
            <h4>处理流程时间线</h4>
            <ul class="timeline">${timelineHtml(record, REPAIR_STAGES)}</ul>
        </div>`;
    openModal({ title: `报修单 #${record.repairId}`, subtitle: '流程进度与节点时间', body, submitText: '关闭', onSubmit: () => {} });
}

// ==================== 投诉服务 ====================
async function loadComplaintsPage() {
    const data = await api('/api/complaints' + (state.session.role === 'ADMIN' ? '?scope=all' : ''));
    state.complaints = data.items;
    renderComplaints();
}

function renderComplaints() {
    const isAdmin = state.session.role === 'ADMIN';
    // 统计卡按五级流程统计，兼容历史三级状态。
    const count = statusList => state.complaints.filter(item => statusList.includes(item.status)).length;
    const accepted = count(['已受理待跟进', '待处理']);
    const assigned = count(['已分派专人核实', '处理中']);
    const verifying = count(['核实中待反馈']);
    const resolving = count(['处理完成待确认']);
    const closed = count(['已结案', '已完成']);
    const rows = state.complaints.length ? state.complaints.map(item => `
        <tr>
            <td class="strong"><button class="link-btn" data-action="view-complaint" data-id="${item.complaintId}">#${item.complaintId}</button></td>
            <td>${escapeHtml(item.residentId)} · ${escapeHtml(item.residentName)}</td>
            <td>${escapeHtml(item.submitDate)}</td>
            <td>${escapeHtml(item.description)}</td>
            <td>${statusBadge(item.status)}</td>
            <td>${item.acceptTime ? escapeHtml(item.acceptTime) : '<span class="muted">—</span>'}</td>
            <td>
                <div class="actions">
                    <button class="ghost-btn" data-action="view-complaint" data-id="${item.complaintId}">时间线</button>
                    ${isAdmin ? `<button class="ghost-btn" data-action="process-complaint" data-id="${item.complaintId}" data-status="${escapeHtml(item.status)}" data-reply="${escapeHtml(item.reply)}">处理</button>` : ''}
                </div>
            </td>
        </tr>`).join('') : `<tr><td colspan="7">${emptyTable('暂无投诉记录')}</td></tr>`;

    pageContainer.innerHTML = `
        <div class="page-enter">
            <div class="stats-grid stats-grid-5" style="margin-top:0">
                <div class="stat-card"><div class="stat-icon amber-bg">受</div><div class="label">已受理待跟进</div><div class="value">${accepted}<small> 单</small></div></div>
                <div class="stat-card"><div class="stat-icon blue-bg">派</div><div class="label">已分派核实</div><div class="value">${assigned}<small> 单</small></div></div>
                <div class="stat-card"><div class="stat-icon blue-bg">核</div><div class="label">核实中</div><div class="value">${verifying}<small> 单</small></div></div>
                <div class="stat-card"><div class="stat-icon amber-bg">复</div><div class="label">完成待确认</div><div class="value">${resolving}<small> 单</small></div></div>
                <div class="stat-card"><div class="stat-icon teal-bg">结</div><div class="label">已结案</div><div class="value">${closed}<small> 单</small></div></div>
            </div>
            <div class="toolbar">
                <div class="toolbar-left"><h3 style="margin:0;font-size:17px">住户投诉报表</h3><span class="badge badge-neutral">共 ${state.complaints.length} 单</span></div>
                <div class="toolbar-right"><button class="primary-btn" data-action="create-complaint">＋ 新建投诉</button></div>
            </div>
            <section class="panel">
                <div class="table-wrap">
                    <table class="data-table">
                        <thead><tr><th>投诉号</th><th>住户</th><th>日期</th><th>投诉内容</th><th>当前状态</th><th>受理时间</th><th>操作</th></tr></thead>
                        <tbody>${rows}</tbody>
                    </table>
                </div>
            </section>
        </div>`;
}

// 打开投诉单详情，展示五级流程时间线。
function openComplaintDetail(complaintId) {
    const record = state.complaints.find(item => item.complaintId === complaintId);
    if (!record) return;
    const body = `
        <div class="detail-grid">
            <div class="detail-item"><span>投诉单号</span><strong>#${record.complaintId}</strong></div>
            <div class="detail-item"><span>住户</span><strong>${escapeHtml(record.residentName)}（${escapeHtml(record.residentId)}）</strong></div>
            <div class="detail-item"><span>提交日期</span><strong>${escapeHtml(record.submitDate)}</strong></div>
            <div class="detail-item"><span>当前状态</span><strong>${statusBadge(record.status)}</strong></div>
        </div>
        <div class="detail-section"><h4>投诉内容</h4><p>${escapeHtml(record.description)}</p></div>
        <div class="detail-section"><h4>物业回复</h4><p>${escapeHtml(record.reply || '-')}</p></div>
        <div class="detail-section">
            <h4>处理流程时间线</h4>
            <ul class="timeline">${timelineHtml(record, COMPLAINT_STAGES)}</ul>
        </div>`;
    openModal({ title: `投诉单 #${record.complaintId}`, subtitle: '流程进度与节点时间', body, submitText: '关闭', onSubmit: () => {} });
}

// ==================== 收费中心 ====================
async function loadFeesPage() {
    const [feeData, dashboardData, billData, residentData] = await Promise.all([
        api('/api/fees'),
        api('/api/dashboard'),
        api('/api/bills'),
        api('/api/residents')
    ]);
    state.fees = feeData.items;
    state.dashboard = dashboardData;
    state.bills = billData.items;
    state.residents = residentData.items;
    renderFees();
}

function renderFees() {
    const isAdmin = state.session.role === 'ADMIN';
    const own = !isAdmin ? state.residents[0] : null;
    const stats = state.dashboard.stats;
    const pendingBills = state.bills.filter(item => item.status === '待缴费');
    const pendingAmount = pendingBills.reduce((sum, item) => sum + Number(item.amount || 0), 0);

    const banner = isAdmin
        ? `<div class="finance-numbers">
                <div><strong>¥ ${money(stats.totalPrepaid)}</strong><span>预付款合计</span></div>
                <div><strong>¥ ${money(stats.totalArrears)}</strong><span>欠费合计</span></div>
                <div><strong>${pendingBills.length}</strong><span>待缴账单</span></div>
                <div><strong>¥ ${money(pendingAmount)}</strong><span>待缴金额</span></div>
           </div>`
        : `<div class="finance-numbers">
                <div><strong>¥ ${money(own?.prepaidAmount)}</strong><span>我的预付款</span></div>
                <div><strong>¥ ${money(own?.arrearsAmount)}</strong><span>我的欠费</span></div>
                <div><strong>${pendingBills.length}</strong><span>待缴账单</span></div>
                <div><button class="ghost-btn" data-action="recharge">充值预付款</button></div>
           </div>`;

    const feeCards = state.fees.map(item => `
        <article class="fee-card">
            <span class="fee-code">${escapeHtml(item.feeId)}</span>
            <h4>${escapeHtml(item.name)}</h4>
            <div class="fee-amount">¥ ${money(item.amount)}</div>
            <div class="fee-cycle">${escapeHtml(item.unit)} · ${escapeHtml(item.cycle)}</div>
            ${isAdmin ? `<div class="fee-actions">
                <button class="ghost-btn" data-action="charge-fee" data-id="${escapeHtml(item.feeId)}">生成账单</button>
                <button class="danger-btn" data-action="delete-fee" data-id="${escapeHtml(item.feeId)}">删除</button>
            </div>` : ''}
        </article>`).join('');

    const billRows = state.bills.length ? state.bills.map(item => `
        <tr>
            <td class="strong">${escapeHtml(item.billId)}</td>
            <td>${escapeHtml(item.residentId)} · ${escapeHtml(item.residentName)}</td>
            <td>${escapeHtml(item.feeName)}</td>
            <td class="money ${item.status === '待缴费' ? 'danger' : ''}">¥ ${money(item.amount)}</td>
            <td>${escapeHtml(item.generateDate)}</td>
            <td>${statusBadge(item.status)}</td>
            <td>${escapeHtml(item.payDate || '-')}</td>
            <td>${!isAdmin && item.status === '待缴费'
                ? `<button class="ghost-btn" data-action="pay-bill" data-id="${escapeHtml(item.billId)}">预付款抵扣</button>`
                : (isAdmin && item.status === '待缴费' ? '<span class="badge badge-pending">等待住户缴费</span>' : '-')}</td>
        </tr>`).join('') : `<tr><td colspan="8">${emptyTable('暂无账单记录')}</td></tr>`;

    const residentRows = state.residents.length ? state.residents.map(item => `
        <tr>
            <td class="strong">${escapeHtml(item.residentId)}</td>
            <td>${escapeHtml(item.name)}</td>
            <td>${escapeHtml(item.phone)}</td>
            <td>${escapeHtml(item.address)}</td>
            <td>${escapeHtml(item.roomTypeName || item.roomTypeId)}</td>
            <td class="money">¥ ${money(item.prepaidAmount)}</td>
            <td class="money ${Number(item.arrearsAmount) > 0 ? 'danger' : ''}">¥ ${money(item.arrearsAmount)}</td>
            ${isAdmin ? `<td><button class="ghost-btn" data-action="charge-fee" data-id="${escapeHtml(state.fees[0]?.feeId || '')}" data-resident="${escapeHtml(item.residentId)}">生成账单</button></td>` : ''}
        </tr>`).join('') : `<tr><td colspan="${isAdmin ? 8 : 7}">${emptyTable('暂无住户数据')}</td></tr>`;

    pageContainer.innerHTML = `
        <div class="page-enter">
            <section class="finance-banner">
                <div><h3>${isAdmin ? '物业账单运营概览' : '我的费用账户'}</h3><p>${isAdmin ? '下发收费只生成待缴账单；住户缴费时优先使用预付款抵扣。' : '待缴账单会显示在这里，可使用预付款余额进行抵扣。'}</p></div>
                ${banner}
            </section>

            <div class="toolbar">
                <div class="toolbar-left"><h3 style="margin:0;font-size:17px">收费项目</h3></div>
                <div class="toolbar-right">${isAdmin ? '<button class="primary-btn" data-action="add-fee">＋ 新增收费项目</button>' : ''}</div>
            </div>
            <div class="fee-grid">${feeCards || emptyTable('暂无收费项目')}</div>

            <section class="panel table-panel">
                <div class="panel-head">
                    <div><h3>账单记录</h3><p>待缴账单优先显示，最近生成的账单在前</p></div>
                    <span class="badge badge-pending">待缴 ${pendingBills.length} 张 · ¥ ${money(pendingAmount)}</span>
                </div>
                <div class="table-wrap">
                    <table class="data-table">
                        <thead><tr><th>账单号</th><th>住户</th><th>收费项目</th><th>金额</th><th>生成日期</th><th>状态</th><th>缴费日期</th><th>操作</th></tr></thead>
                        <tbody>${billRows}</tbody>
                    </table>
                </div>
            </section>

            <section class="panel table-panel">
                <div class="panel-head">
                    <div><h3>${isAdmin ? '全部住户' : '我的住户信息'}</h3><p>${isAdmin ? '管理员可为任意住户生成账单' : '普通住户不显示账单生成入口'}</p></div>
                    <span class="badge badge-neutral">${state.residents.length} 名住户</span>
                </div>
                <div class="table-wrap">
                    <table class="data-table">
                        <thead><tr><th>住户编号</th><th>姓名</th><th>电话</th><th>联系地址</th><th>房型</th><th>预付款</th><th>欠费</th>${isAdmin ? '<th>操作</th>' : ''}</tr></thead>
                        <tbody>${residentRows}</tbody>
                    </table>
                </div>
            </section>
        </div>`;
}
// ==================== 弹窗表单与交互操作 ====================
function roomTypeOptions(selectedId = '') {
    return state.roomTypes.map(item => `
        <option value="${escapeHtml(item.roomTypeId)}" ${item.roomTypeId === selectedId ? 'selected' : ''}>
            ${escapeHtml(item.roomTypeId)} · ${escapeHtml(item.typeName)}
        </option>`).join('');
}

function feeOptions(selectedId = '') {
    return state.fees.map(item => `
        <option value="${escapeHtml(item.feeId)}" ${item.feeId === selectedId ? 'selected' : ''}>
            ${escapeHtml(item.feeId)} · ${escapeHtml(item.name)} · ¥${money(item.amount)}
        </option>`).join('');
}

function openEditCommunity() {
    const community = state.community;
    openModal({
        title: '编辑小区资料',
        subtitle: '修改后会立即写入本地数据文件',
        body: `<div class="form-grid">
            <div class="form-group full"><label>小区名称</label><input name="name" required value="${escapeHtml(community?.name)}"></div>
            <div class="form-group"><label>楼宇总数</label><input name="buildingCount" type="number" min="1" required value="${community?.buildingCount || 1}"></div>
            <div class="form-group"><label>总建筑面积（㎡）</label><input name="totalArea" type="number" min="1" step="0.01" required value="${community?.totalArea || 0}"></div>
            <div class="form-group full"><label>小区地址</label><input name="address" required value="${escapeHtml(community?.address)}"></div>
        </div>`,
        async onSubmit(data) {
            await api('/api/community/update', data);
            toast('小区资料已更新');
            await loadCurrentPage();
        }
    });
}

function openRoomTypeModal(item = null) {
    const editing = Boolean(item);
    openModal({
        title: editing ? `编辑房型 ${item.roomTypeId}` : '新增房型',
        subtitle: '房型编号由系统自动生成',
        body: `<div class="form-grid">
            <div class="form-group full"><label>房型名称</label><input name="typeName" required value="${escapeHtml(item?.typeName || '')}" placeholder="例如：两室一厅"></div>
            <div class="form-group full"><label>单套建筑面积（㎡）</label><input name="buildingArea" type="number" min="1" step="0.01" required value="${item?.buildingArea || ''}"></div>
            ${editing ? `<input type="hidden" name="roomTypeId" value="${escapeHtml(item.roomTypeId)}">` : ''}
        </div>`,
        async onSubmit(data) {
            await api(editing ? '/api/roomtypes/update' : '/api/roomtypes/add', data);
            toast(editing ? '房型已更新' : '房型已新增');
            await loadCurrentPage();
        }
    });
}

function openResidentModal(item = null) {
    const editing = Boolean(item);
    const isAdmin = state.session.role === 'ADMIN';
    openModal({
        title: editing ? `编辑住户 ${item.residentId}` : '新增住户',
        subtitle: editing ? '更新住户基本资料与费用余额' : '新住户默认登录账号与住户编号相同',
        body: `<div class="form-grid">
            ${editing ? `<input type="hidden" name="residentId" value="${escapeHtml(item.residentId)}">` : ''}
            <div class="form-group"><label>姓名</label><input name="name" required value="${escapeHtml(item?.name || '')}"></div>
            <div class="form-group"><label>联系电话</label><input name="phone" required value="${escapeHtml(item?.phone || '')}"></div>
            <div class="form-group full"><label>联系地址</label><input name="address" required value="${escapeHtml(item?.address || '')}"></div>
            ${!editing ? `<div class="form-group"><label>房型</label><select name="roomTypeId" required>${roomTypeOptions()}</select></div>
                          <div class="form-group"><label>初始密码</label><input name="password" value="123456" required></div>` : `<div class="form-group"><label>房型</label><input value="${escapeHtml(item?.roomTypeName || item?.roomTypeId || '')}" disabled></div>`}
            ${isAdmin ? `<div class="form-group"><label>预付款</label><input name="prepaidAmount" type="number" min="0" step="0.01" value="${item?.prepaidAmount ?? 0}"></div>
                         <div class="form-group"><label>欠费金额</label><input name="arrearsAmount" type="number" min="0" step="0.01" value="${item?.arrearsAmount ?? 0}"></div>` : ''}
        </div>`,
        async onSubmit(data) {
            await api(editing ? '/api/residents/update' : '/api/residents/add', data);
            toast(editing ? '住户资料已更新' : '住户已新增');
            await loadCurrentPage();
        }
    });
}

function openParkingModal(parkingId, residentId) {
    openModal({
        title: `分配车位 ${parkingId}`,
        subtitle: '输入住户编号完成分配；输入 - 表示释放该车位',
        body: `<div class="form-grid"><div class="form-group full"><label>住户编号</label><input name="residentId" value="${escapeHtml(residentId || '')}" placeholder="例如：R001，或输入 - 释放"></div></div>
               <input type="hidden" name="parkingId" value="${escapeHtml(parkingId)}">`,
        async onSubmit(data) {
            await api('/api/parking/assign', data);
            toast('车位分配已更新');
            await loadCurrentPage();
        }
    });
}

function openRepairModal() {
    const isAdmin = state.session.role === 'ADMIN';
    openModal({
        title: '新建报修工单',
        subtitle: '提交后状态默认为“待处理”',
        body: `<div class="form-grid">
            ${isAdmin ? '<div class="form-group"><label>住户编号</label><input name="residentId" placeholder="例如：R001"></div>' : ''}
            <div class="form-group"><label>报修日期</label><input name="submitDate" type="date"></div>
            <div class="form-group full"><label>报修内容</label><textarea name="description" required placeholder="请描述故障位置和具体情况"></textarea></div>
        </div>`,
        async onSubmit(data) {
            await api('/api/repairs/create', data);
            toast('报修工单已提交');
            await loadCurrentPage();
        }
    });
}

function openProcessRepair(button) {
    openModal({
        title: `处理报修单 #${button.dataset.id}`,
        subtitle: '更新处理状态和维修说明',
        body: `<div class="form-grid">
            <div class="form-group full"><label>推进到状态</label><select name="status">
                ${REPAIR_STAGES.map(stage => `<option ${button.dataset.status === stage.status ? 'selected' : ''}>${stage.status}</option>`).join('')}
            </select></div>
            <div class="form-group full"><label>处理说明</label><textarea name="reply" required>${escapeHtml(button.dataset.reply)}</textarea></div>
            <input type="hidden" name="repairId" value="${escapeHtml(button.dataset.id)}">
        </div>`,
        async onSubmit(data) {
            await api('/api/repairs/process', data);
            toast('报修处理结果已保存');
            await loadCurrentPage();
        }
    });
}

function openComplaintModal() {
    const isAdmin = state.session.role === 'ADMIN';
    openModal({
        title: '新建投诉记录',
        subtitle: '物业收到后会及时跟进',
        body: `<div class="form-grid">
            ${isAdmin ? '<div class="form-group"><label>住户编号</label><input name="residentId" placeholder="例如：R001"></div>' : ''}
            <div class="form-group"><label>投诉日期</label><input name="submitDate" type="date"></div>
            <div class="form-group full"><label>投诉内容</label><textarea name="description" required placeholder="请详细描述需要物业处理的问题"></textarea></div>
        </div>`,
        async onSubmit(data) {
            await api('/api/complaints/create', data);
            toast('投诉记录已提交');
            await loadCurrentPage();
        }
    });
}

function openProcessComplaint(button) {
    openModal({
        title: `处理投诉单 #${button.dataset.id}`,
        subtitle: '更新处理状态和物业回复',
        body: `<div class="form-grid">
            <div class="form-group full"><label>推进到状态</label><select name="status">
                ${COMPLAINT_STAGES.map(stage => `<option ${button.dataset.status === stage.status ? 'selected' : ''}>${stage.status}</option>`).join('')}
            </select></div>
            <div class="form-group full"><label>物业回复</label><textarea name="reply" required>${escapeHtml(button.dataset.reply)}</textarea></div>
            <input type="hidden" name="complaintId" value="${escapeHtml(button.dataset.id)}">
        </div>`,
        async onSubmit(data) {
            await api('/api/complaints/process', data);
            toast('投诉处理结果已保存');
            await loadCurrentPage();
        }
    });
}

function openFeeModal() {
    openModal({
        title: '新增收费项目',
        subtitle: '收费编号由系统自动生成',
        body: `<div class="form-grid">
            <div class="form-group full"><label>收费名称</label><input name="name" required placeholder="例如：物业管理费"></div>
            <div class="form-group"><label>收费金额</label><input name="amount" type="number" min="0.01" step="0.01" required></div>
            <div class="form-group"><label>收费单位</label><input name="unit" value="元/月" required></div>
            <div class="form-group full"><label>收费周期</label><input name="cycle" value="每月" required></div>
        </div>`,
        async onSubmit(data) {
            await api('/api/fees/add', data);
            toast('收费项目已新增');
            await loadCurrentPage();
        }
    });
}

function openChargeFeeModal(feeId = '', residentId = '') {
    if (!state.fees.length) {
        toast('请先新增收费项目', 'error');
        return;
    }
    openModal({
        title: '为住户生成账单',
        subtitle: '下发收费只生成待缴账单，不会立即扣减预付款',
        body: `<div class="form-grid">
            <div class="form-group"><label>住户编号</label><input name="residentId" required value="${escapeHtml(residentId)}" placeholder="例如：R001"></div>
            <div class="form-group"><label>收费项目</label><select name="feeId">${feeOptions(feeId)}</select></div>
        </div>`,
        submitText: '生成待缴账单',
        async onSubmit(data) {
            const result = await api('/api/fees/charge', data);
            toast(result.message || '账单已生成');
            await loadCurrentPage();
        }
    });
}

function openRechargeModal() {
    openModal({
        title: '充值预付款',
        subtitle: '充值金额将进入当前住户预付款余额，可用于抵扣待缴账单',
        body: `<div class="form-grid"><div class="form-group full"><label>金额（元）</label><input name="amount" type="number" min="0.01" step="0.01" required autofocus></div></div>`,
        submitText: '确认充值',
        async onSubmit(data) {
            await api('/api/fees/recharge', data);
            toast('充值成功');
            await loadCurrentPage();
        }
    });
}

function openBillPaymentModal(billId) {
    const bill = state.bills.find(item => item.billId === billId);
    if (!bill) {
        toast('未找到该账单', 'error');
        return;
    }
    if (bill.status === '已缴费') {
        toast('该账单已缴费', 'error');
        return;
    }
    openModal({
        title: `缴纳账单 ${bill.billId}`,
        subtitle: '系统将优先从预付款余额中抵扣；余额不足时保留剩余待缴金额',
        body: `<div class="form-grid">
            <div class="form-group"><label>收费项目</label><input value="${escapeHtml(bill.feeName)}" disabled></div>
            <div class="form-group"><label>待缴金额</label><input value="¥ ${money(bill.amount)}" disabled></div>
            <div class="form-group"><label>生成日期</label><input value="${escapeHtml(bill.generateDate)}" disabled></div>
            <div class="form-group"><label>当前状态</label><input value="${escapeHtml(bill.status)}" disabled></div>
            <input type="hidden" name="billId" value="${escapeHtml(bill.billId)}">
        </div>`,
        submitText: '用预付款抵扣',
        async onSubmit(data) {
            const result = await api('/api/fees/pay', data);
            toast(result.message || '缴费成功');
            await loadCurrentPage();
        }
    });
}
// 页面内所有按钮统一通过 data-action 分派，减少重复事件代码。
pageContainer.addEventListener('click', async event => {
    const button = event.target.closest('[data-action]');
    if (!button) return;
    const action = button.dataset.action;

    if (action === 'navigate') {
        await navigate(button.dataset.page);
        return;
    }
    if (action === 'edit-community') return openEditCommunity();
    if (action === 'add-roomtype') return openRoomTypeModal();
    if (action === 'edit-roomtype') {
        const roomType = state.roomTypes.find(item => item.roomTypeId === button.dataset.id);
        return openRoomTypeModal(roomType);
    }
    if (action === 'delete-roomtype') {
        return openConfirm({
            title: '删除房型',
            message: `确认删除房型 ${button.dataset.id}？仍被住户使用的房型无法删除。`,
            onConfirm: async () => {
                await api('/api/roomtypes/delete', { roomTypeId: button.dataset.id });
                toast('房型已删除');
                await loadCurrentPage();
            }
        });
    }
    if (action === 'add-resident') return openResidentModal();
    if (action === 'view-resident') {
        const resident = state.residents.find(item => item.residentId === button.dataset.id);
        if (resident) openResidentDetail(resident);
        return;
    }
    if (action === 'resident-sort') {
        const key = button.dataset.key;
        if (residentView.sortKey === key) {
            residentView.sortDir = residentView.sortDir === 'asc' ? 'desc' : 'asc';
        } else {
            residentView.sortKey = key;
            residentView.sortDir = 'asc';
        }
        residentView.page = 1;
        return renderResidents();
    }
    if (action === 'resident-page') {
        residentView.page = Number(button.dataset.pageNum);
        return renderResidents();
    }
    if (action === 'edit-resident') {
        const resident = state.residents.find(item => item.residentId === button.dataset.id);
        return openResidentModal(resident);
    }
    if (action === 'delete-resident') {
        return openConfirm({
            title: '删除住户',
            message: `确认删除住户 ${button.dataset.id} 及其报修、投诉、登录账号？车位会保留并释放。`,
            onConfirm: async () => {
                await api('/api/residents/delete', { residentId: button.dataset.id });
                toast('住户已删除');
                await loadCurrentPage();
            }
        });
    }
    if (action === 'assign-parking') return openParkingModal(button.dataset.id, button.dataset.resident);
    if (action === 'view-repair') return openRepairDetail(Number(button.dataset.id));
    if (action === 'view-complaint') return openComplaintDetail(Number(button.dataset.id));
    if (action === 'create-repair') return openRepairModal();
    if (action === 'process-repair') return openProcessRepair(button);
    if (action === 'create-complaint') return openComplaintModal();
    if (action === 'process-complaint') return openProcessComplaint(button);
    if (action === 'add-fee') return openFeeModal();
    if (action === 'charge-fee') return openChargeFeeModal(button.dataset.id, button.dataset.resident || '');
    if (action === 'delete-fee') {
        return openConfirm({
            title: '删除收费项目',
            message: `确认删除收费项目 ${button.dataset.id}？已下发到住户账户的金额不会回退。`,
            onConfirm: async () => {
                await api('/api/fees/delete', { feeId: button.dataset.id });
                toast('收费项目已删除');
                await loadCurrentPage();
            }
        });
    }
    if (action === 'recharge') return openRechargeModal();
    if (action === 'pay-bill') return openBillPaymentModal(button.dataset.id);
});

// ==================== 键盘快捷键 ====================
document.addEventListener('keydown', event => {
    if (event.key === 'Escape') {
        closeModal();
        return;
    }
    if (!appView.classList.contains('hidden') && event.altKey && /^[1-7]$/.test(event.key)) {
        event.preventDefault();
        const pages = ['dashboard', 'community', 'residents', 'parking', 'repairs', 'complaints', 'fees'];
        navigate(pages[Number(event.key) - 1]);
        return;
    }
    const tag = document.activeElement?.tagName;
    const typing = tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT';
    if (typing || modalRoot.innerHTML.trim() !== '') return;
    if (event.key === '/' && !globalSearchWrap.classList.contains('hidden')) {
        event.preventDefault();
        globalSearch.focus();
    } else if (event.key.toLowerCase() === 'r' && !event.ctrlKey && !event.metaKey) {
        loadCurrentPage();
    }
});

// ==================== 启动 ====================
(async function init() {
    try {
        const session = await api('/api/session');
        if (session.loggedIn) {
            state.session = session;
            showApp();
        } else {
            showLogin();
        }
    } catch (error) {
        showLogin();
        toast('无法连接本地服务，请确认 C++ 程序正在运行', 'error');
    }
})();